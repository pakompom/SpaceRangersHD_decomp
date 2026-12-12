#include "srhd/game/config/micro_module.hpp"
#include "srhd/game/script/scr.hpp"
#include "srhd/game/script_fun/script_fun.hpp"
#include "srhd/resources/config_tree.hpp"
#include "srhd/script/error.hpp"
#include "srhd/script/program.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace {

using srhd::game::script::LoadScriptDefinition;
using srhd::game::script::ScriptDefinition;
using srhd::game::script::ScriptVariable;
using srhd::game::script::ScriptVariableKind;
using srhd::game::script_fun::EtherEntry;
using srhd::game::script_fun::GalaxyEventEntry;
using srhd::game::script_fun::k_hull_type_special;
using srhd::game::script_fun::k_item_type_hull;
using srhd::game::script_fun::k_owner_pirate;
using srhd::game::script_fun::k_owner_uninhabited;
using srhd::game::script_fun::k_order_follow_ship;
using srhd::game::script_fun::k_item_type_engine;
using srhd::game::script_fun::k_order_jump;
using srhd::game::script_fun::k_order_jump_hole;
using srhd::game::script_fun::k_order_move;
using srhd::game::script_fun::k_order_takeoff;
using srhd::game::script_fun::k_ship_type_pirate;
using srhd::game::script_fun::k_ship_type_ranger;
using srhd::game::script_fun::k_screen_game_end;
using srhd::game::script_fun::k_star_faction_coalition;
using srhd::game::script_fun::k_star_faction_dominators;
using srhd::game::script_fun::PlanetGoodsSlot;
using srhd::game::script_fun::ScriptFunState;
using srhd::game::script_fun::ScriptItemClass;
using srhd::game::script_fun::ScriptItemObject;
using srhd::game::script_fun::ScriptObjectKind;
using srhd::game::script_fun::ShipInfo;
using srhd::game::script_fun::PlanetInfo;
using srhd::game::script_fun::StarInfo;
using srhd::game::script_fun::k_owner_feyan;
using srhd::game::script_fun::k_owner_human;
using srhd::game::script_fun::k_owner_pirate;
using srhd::game::script_fun::k_owner_uninhabited;
using srhd::game::script_fun::k_ship_type_pirate;
using srhd::game::script_fun::k_ship_type_ranger;
using srhd::game::script_fun::k_ship_type_transport;
using srhd::game::script_fun::k_ship_type_warrior;
using srhd::game::script_fun::k_transport_type_diplomat;
using srhd::game::script_fun::k_transport_type_liner;
using srhd::game::script_fun::k_transport_type_transport;
using srhd::game::script_fun::k_slot_afterburner;
using srhd::game::script_fun::k_item_type_radar;
using srhd::game::script_fun::k_item_type_fuel_tanks;
using srhd::game::script_fun::k_item_type_engine;
using srhd::game::script_fun::k_warrior_type_regular;
using srhd::game::script_fun::ToUtf8;
using srhd::game::script_fun::ToUtf16;
using srhd::game::script_fun::make_script_fun_builtins;
using srhd::script::BuiltinRegistry;
using srhd::script::Program;
using srhd::script::ScriptError;
using srhd::script::Value;

int failures = 0;

void check(bool condition, const std::string& description) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", description.c_str());
  }
}

void check_equal(std::int64_t actual, std::int64_t expected,
                 const std::string& description) {
  if (actual != expected) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s (got %lld, expected %lld)\n",
                 description.c_str(), static_cast<long long>(actual),
                 static_cast<long long>(expected));
  }
}

void check_text(const std::string& actual, const std::string& expected,
                const std::string& description) {
  if (actual != expected) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s (got \"%s\", expected \"%s\")\n",
                 description.c_str(), actual.c_str(), expected.c_str());
  }
}

std::vector<std::uint8_t> read_fixture(const std::string& name) {
  const auto path = std::filesystem::path(__FILE__).parent_path() /
                    ".." / "script" / "scr" / "fixtures" / name;
  std::ifstream file(path, std::ios::binary);
  if (!file) {
    std::fprintf(stderr, "FAIL: cannot open fixture %s\n",
                 path.string().c_str());
    ++failures;
    return {};
  }
  return std::vector<std::uint8_t>(std::istreambuf_iterator<char>(file),
                                   std::istreambuf_iterator<char>());
}

ScriptDefinition load_fixture(const std::string& name) {
  return LoadScriptDefinition(read_fixture(name));
}

Program make_program(const std::string& source, ScriptFunState& state) {
  BuiltinRegistry builtins = make_script_fun_builtins(state);
  return Program(source, builtins);
}

// The engine only assigns to variables the parser declared, so the scratch
// variables an ad-hoc snippet writes to have to exist before run().
void declare(Program& program, std::initializer_list<const char*> names) {
  for (const char* name : names) {
    if (!program.has_variable(name)) {
      program.variables()[name] = Value();
    }
  }
}

void seed_variables(Program& program, const ScriptDefinition& definition) {
  for (const ScriptVariable& variable : definition.local_variables) {
    Value value;
    switch (variable.kind) {
    case ScriptVariableKind::kDword:
      value = Value::from_dword(variable.dword_value);
      break;
    case ScriptVariableKind::kFloat:
      value = Value::from_float(variable.float_value);
      break;
    case ScriptVariableKind::kString:
      value = Value::from_string(ToUtf8(variable.string_value));
      break;
    default:
      value = Value::from_int(variable.int_value);
      break;
    }
    program.variables()[ToUtf8(variable.name)] = value;
  }
}

// D58: the shared scope of the mission scripts.  Every script of a series links
// against it (source/script/aScript.pas:1207,2807), so the variables of one
// script are visible to the next one.
void seed_shared_variables(std::map<std::string, Value>& shared,
                           const ScriptDefinition& definition) {
  for (const ScriptVariable& variable : definition.shared_variables) {
    Value value;
    switch (variable.kind) {
    case ScriptVariableKind::kDword:
      value = Value::from_dword(variable.dword_value);
      break;
    case ScriptVariableKind::kFloat:
      value = Value::from_float(variable.float_value);
      break;
    case ScriptVariableKind::kString:
      value = Value::from_string(ToUtf8(variable.string_value));
      break;
    default:
      value = Value::from_int(variable.int_value);
      break;
    }
    shared[ToUtf8(variable.name)] = value;
  }
}

// The mission scripts bind one ship per declared group, in declaration order,
// so group i owns ship i + 1.
void bind_definition_groups(ScriptFunState& state,
                            const ScriptDefinition& definition) {
  for (std::size_t i = 0; i < definition.groups.size(); ++i) {
    state.SetGroupShip(static_cast<std::int32_t>(i),
                       static_cast<std::uint32_t>(i + 1));
  }
}

bool throws_script_error(Program& program) {
  try {
    program.run();
  } catch (const ScriptError&) {
    return true;
  }
  return false;
}

// A state program is the entry code plus the state code; the fixtures only
// ever fill one of the two, and empty states stay empty.
std::string state_source(const srhd::game::script::ScriptState& script_state) {
  std::string source;
  const std::string entry = ToUtf8(script_state.entry_code);
  const std::string body = ToUtf8(script_state.state_code);
  if (!entry.empty()) {
    source += entry;
    source += "\n";
  }
  if (!body.empty()) {
    source += body;
  }
  return source;
}

std::uint32_t make_state(ScriptFunState& state) {
  state.AddShip(u"RangerCenter");
  state.AddShip(u"SuperBridge");
  state.AddShip(u"MerchantCenter");
  state.AddShip(u"Drone");
  const std::uint32_t player = state.AddShip(u"Player");
  state.AddShip(u"Partner");
  state.AddShip(u"FakeAsteroid");
  state.player_ship = player;
  // One ship per group, mirroring the mission scripts' group layout.
  for (std::size_t i = 0; i < state.ships.size(); ++i) {
    state.SetGroupShip(static_cast<std::int32_t>(i),
                       static_cast<std::uint32_t>(i + 1));
  }
  return player;
}

void test_ship_and_group_builtins() {
  ScriptFunState state;
  const std::uint32_t player = make_state(state);
  Program program = make_program(
      "rc = 1;\n"
      "pl = 5;\n"
      "vName = ShipName(rc);\n"
      "vMoney = ShipMoney(rc);\n"
      "ShipMoney(rc, 250);\n"
      "vMoney2 = ShipMoney(rc);\n"
      "ShipMoney(rc, -5);\n"
      "vMoney3 = ShipMoney(rc);\n"
      "vId = Id(rc);\n"
      "vPlayerId = Id(pl);\n"
      "vStar = ShipStar(rc);\n"
      "vPlanet = GetShipPlanet(rc);\n"
      "vInStar = ShipInStar(rc, 3);\n"
      "rc2 = 0;\n"
      "vInStarNil = ShipInStar(rc2, 3);\n"
      "vInSpace = ShipInNormalSpace(rc);\n"
      "ShipOut(rc);\n"
      "vInSpace2 = ShipInNormalSpace(rc);\n"
      "ShipOut();\n"
      "vPlayerInSpace = ShipInNormalSpace(pl);\n"
      "vG2S = GroupToShip(0);\n"
      "vGC = GroupCount(0);\n"
      "vCountIn = CountIn(0);\n"
      "vPlayer = Player();\n",
      state);
  declare(program, {"rc", "pl", "rc2", "vName", "vMoney", "vMoney2", "vMoney3",
                    "vId", "vPlayerId", "vStar", "vPlanet", "vInStar",
                    "vInStarNil", "vInSpace", "vInSpace2", "vPlayerInSpace",
                    "vG2S", "vGC", "vCountIn", "vPlayer"});
  program.run();

  check_text(program.variable("vName").as_string(), "RangerCenter",
             "ShipName returns the ship name");
  check_equal(program.variable("vMoney").as_int(), 0,
              "ShipMoney starts at zero");
  check_equal(program.variable("vMoney2").as_int(), 250,
              "ShipMoney writes the new value");
  check_equal(program.variable("vMoney3").as_int(), 0,
              "ShipMoney clamps negative money to zero");
  check_equal(program.variable("vId").as_int(), 1, "Id returns the ship id");
  check_equal(program.variable("vPlayerId").as_int(), 5,
              "Id returns the player ship id");
  check_equal(program.variable("vStar").as_int(), -1,
              "ShipStar reports -1 for an unbound star");
  check_equal(program.variable("vPlanet").as_int(), -1,
              "GetShipPlanet reports -1 for a ship in space");
  check_equal(program.variable("vInStar").as_int(), 0,
              "ShipInStar is false for another star");
  check_equal(program.variable("vInStarNil").as_int(), 0,
              "ShipInStar tolerates a nil ship");
  check_equal(program.variable("vInSpace").as_int(), 1,
              "ShipInNormalSpace is true before ShipOut");
  check_equal(program.variable("vInSpace2").as_int(), 0,
              "ShipOut clears ShipInNormalSpace");
  check_equal(program.variable("vPlayerInSpace").as_int(), 0,
              "ShipOut() without an argument uses the player ship");
  check_equal(program.variable("vG2S").as_int(), 1,
              "GroupToShip returns the bound ship id");
  check_equal(program.variable("vGC").as_int(), 1, "GroupCount counts the group");
  check_equal(program.variable("vCountIn").as_int(), 1,
              "CountIn counts the group members");
  check_equal(program.variable("vPlayer").as_int(),
              static_cast<std::int64_t>(player),
              "Player returns the player ship id");
  check(state.FindShip(player)->in_space == false,
        "the player ship really left normal space");
}

void test_ship_errors() {
  ScriptFunState state;
  make_state(state);
  Program nil_name = make_program("v = ShipName(0);", state);
  declare(nil_name, {"v"});
  check(throws_script_error(nil_name), "ShipName raises on a nil ship");

  ScriptFunState other;
  make_state(other);
  Program bad_group = make_program("v = GroupToShip(9);", other);
  declare(bad_group, {"v"});
  check(throws_script_error(bad_group), "GroupToShip raises on an unknown group");

  ScriptFunState arity;
  make_state(arity);
  Program wrong_arity = make_program("v = ShipInStar(1);", arity);
  declare(wrong_arity, {"v"});
  check(throws_script_error(wrong_arity), "ShipInStar raises on a bad arity");
}

void test_ship_destroy_and_join() {
  ScriptFunState state;
  const std::uint32_t player = make_state(state);
  Program program = make_program(
      "x = 1;\n"
      "vBefore = ShipDestroy(x);\n"
      "vAfter = ShipDestroy(x);\n"
      "ShipDestroy(x, 0);\n"
      "vUndestroyed = ShipDestroy(x);\n"
      "y = 3;\n"
      "ShipJoin(2, y);\n"
      "vJoined = GroupToShip(2);\n"
      "ShipJoin(2, 0);\n"
      "vStillJoined = GroupToShip(2);\n"
      "ShipJoin(9, y);\n"
      "vLateGroup = GroupToShip(9);\n",
      state);
  declare(program, {"x", "y", "vBefore", "vAfter", "vUndestroyed", "vJoined",
                    "vStillJoined", "vLateGroup"});
  program.run();

  check_equal(program.variable("vBefore").as_int(), 0,
              "ShipDestroy reports the previous queued flag");
  check_equal(program.variable("vAfter").as_int(), 1,
              "ShipDestroy reports the flag set by the first call");
  check_equal(program.variable("vUndestroyed").as_int(), 0,
              "ShipDestroy(ship, 0) clears the queued flag");
  check_equal(program.variable("vJoined").as_int(), 3,
              "ShipJoin binds the ship to the group");
  check_equal(program.variable("vStillJoined").as_int(), 3,
              "ShipJoin(group, 0) leaves the binding alone");
  check_equal(program.variable("vLateGroup").as_int(), 3,
              "ShipJoin grows the group table");
  check(state.FindShip(player) != nullptr, "the player ship still resolves");
}

void test_transfer_ship() {
  ScriptFunState state;
  make_state(state);
  Program program = make_program(
      "x = 1;\n"
      "TransferShip(x, 0);\n"
      "vStar = ShipStar(x);\n"
      "vInSpace = ShipInNormalSpace(x);\n"
      "TransferShip(x, 4);\n"
      "vStar2 = ShipStar(x);\n"
      "vInSpace2 = ShipInNormalSpace(x);\n"
      "vPlanet = GetShipPlanet(x);\n",
      state);
  declare(program, {"x", "vStar", "vInSpace", "vStar2", "vInSpace2", "vPlanet"});
  program.run();

  check_equal(program.variable("vStar").as_int(), -1,
              "TransferShip with a nil destination is a no-op");
  check_equal(program.variable("vInSpace").as_int(), 1,
              "TransferShip with a nil destination keeps the ship in space");
  check_equal(program.variable("vStar2").as_int(), 4,
              "TransferShip moves the ship to the destination");
  check_equal(program.variable("vInSpace2").as_int(), 0,
              "TransferShip lands the ship");
  check_equal(program.variable("vPlanet").as_int(), -1,
              "TransferShip forgets the docked planet");
}

void test_format() {
  ScriptFunState state;
  const std::uint32_t player = make_state(state);
  Program program = make_program(
      "v1 = Format(\"<0> and <1>\", \"<0>\", \"Alpha\", \"<1>\", \"Beta\");\n"
      "v2 = Format(\"plain<br>line<ll>para\");\n"
      "v3 = Format(\"<0>\", \"<0>\", \"X\", \"255,240,100\");\n"
      "v4 = Format(\"<0>\", \"<0>\", \"\");\n"
      "v5 = Format(\"Hi <Player>\");\n",
      state);
  declare(program, {"v1", "v2", "v3", "v4", "v5"});
  program.run();

  check_text(program.variable("v1").as_string(),
             "<color=255,240,100>Alpha</color> and "
             "<color=255,240,100>Beta</color>",
             "Format substitutes every pair inside the default colour");
  check_text(program.variable("v2").as_string(), "plain\r\nline\r\n \r\npara",
             "Format expands <br> and <ll>");
  check_text(program.variable("v3").as_string(),
             "<color=255,240,100>X</color>",
             "Format uses the trailing native colour argument");
  check_text(program.variable("v4").as_string(), "",
             "Format leaves an empty substitution empty");
  check_text(program.variable("v5").as_string(),
             "Hi <color=255,240,100>Player</color>",
             "Format expands <Player>");
  check(state.FindShip(player) != nullptr, "the player ship still resolves");
}

void test_dialog_builtins() {
  ScriptFunState state;
  Program program = make_program(
      "DText(\"hello\");\n"
      "DText(\"<clr>gold<clrEnd>\");\n"
      "DAdd(3);\n"
      "DChange(7);\n"
      "DAnswer(\"answer\");\n"
      "ChangeState(6);\n"
      "SkipGreeting();\n",
      state);
  program.run();

  const std::vector<std::string> expected = {
      "DText:hello", "DText:<color=255,240,100>gold</color>", "DAdd:3",
      "DChange:7", "DAnswer:answer"};
  check_equal(static_cast<std::int64_t>(state.dialog_log.size()),
              static_cast<std::int64_t>(expected.size()),
              "the dialog log records one entry per D* call");
  for (std::size_t i = 0; i < expected.size() && i < state.dialog_log.size();
       ++i) {
    check_text(ToUtf8(state.dialog_log[i]), expected[i],
               "dialog log entry " + std::to_string(i));
  }
  check_equal(state.dialog_index, 7, "DChange stores the dialog index");
  check_equal(state.current_state, 6, "ChangeState stores the state index");
  check(state.skip_greeting, "SkipGreeting flips the flag");
}

void test_dialog_arity_errors() {
  ScriptFunState state;
  Program program = make_program("DAdd(1, 2);", state);
  check(throws_script_error(program), "DAdd raises on a bad arity");

  ScriptFunState other;
  Program change_state = make_program("ChangeState('Landing');", other);
  check(throws_script_error(change_state),
        "ChangeState raises on a state name without a state table");
}

void test_tips_turn_and_sound() {
  ScriptFunState state;
  Program program = make_program(
      "vTurn = CurTurn();\n"
      "CurTurn(42);\n"
      "vTurn2 = CurTurn();\n"
      "Tips(5);\n"
      "vTip = TipsState(5);\n"
      "vOther = TipsState(6);\n"
      "Sound('Sound.Buy');\n"
      "AddPlanetNews(\"news\");\n",
      state);
  declare(program, {"vTurn", "vTurn2", "vTip", "vOther"});
  program.run();

  check_equal(program.variable("vTurn").as_int(), 0, "CurTurn starts at zero");
  check_equal(program.variable("vTurn2").as_int(), 42,
              "CurTurn(value) writes the turn");
  check_equal(state.turn, 42, "CurTurn(value) updates the state");
  check_equal(program.variable("vTip").as_int(), 1, "Tips marks the tip shown");
  check_equal(program.variable("vOther").as_int(), 0,
              "TipsState is false for an untouched tip");
  check_equal(static_cast<std::int64_t>(state.sounds.size()), 1,
              "Sound records one entry");
  check_text(ToUtf8(state.sounds[0]), "Sound.Buy", "Sound stores the name");
  check_equal(static_cast<std::int64_t>(state.planet_news.size()), 1,
              "AddPlanetNews records one entry");
  check_text(ToUtf8(state.planet_news[0]), "news",
             "AddPlanetNews stores the text");
}

void test_ether_builtins() {
  ScriptFunState state;
  EtherEntry entry;
  entry.key = ToUtf16("kept");
  entry.kind = 4;
  state.ethers.push_back(entry);
  Program program = make_program(
      "Ether(3, 'k1', 'txt');\n"
      "vKind = EtherState('k1');\n"
      "vMissing = EtherState('nope');\n"
      "vNilTarget = Ether(3, 'k2', 'txt', 0);\n"
      "vNilTargetKind = EtherState('k2');\n"
      "vOverwrite = Ether(3, 'k1', 'new');\n"
      "vKind2 = EtherState('k1');\n"
      "EtherIdDelete('k1');\n"
      "vDeleted = EtherState('k1');\n",
      state);
  declare(program, {"vKind", "vMissing", "vNilTarget", "vNilTargetKind",
                    "vOverwrite", "vKind2", "vDeleted"});
  program.run();

  check_equal(program.variable("vKind").as_int(), 3,
              "Ether records the bubble kind");
  check_equal(program.variable("vMissing").as_int(), -1,
              "EtherState reports -1 for an unknown key");
  check_equal(program.variable("vNilTarget").as_int(), 0,
              "Ether with a nil target returns 0");
  check_equal(program.variable("vNilTargetKind").as_int(), -1,
              "Ether with a nil target records nothing");
  check_equal(program.variable("vOverwrite").as_int(), 1,
              "Ether updates an existing bubble");
  check_equal(program.variable("vKind2").as_int(), 3,
              "the updated bubble keeps its key");
  check_equal(static_cast<std::int64_t>(state.ethers.size()), 1,
              "the pre-existing bubble survives");
  check_equal(program.variable("vDeleted").as_int(), -1,
              "EtherIdDelete removes the bubble");
}

void test_galaxy_events() {
  ScriptFunState state;
  GalaxyEventEntry event;
  event.turn = 5;
  event.type = u"PlayerSellsGoodsToPlanet";
  event.data = {1, 2, 3};
  state.galaxy_events.push_back(event);
  Program program = make_program(
      "vCount = GalaxyEvents();\n"
      "vType = GalaxyEventType(0);\n"
      "vDate = GalaxyEventDate(0);\n"
      "vSize = GalaxyEventData(0);\n"
      "vD0 = GalaxyEventData(0, 0);\n"
      "vD2 = GalaxyEventData(0, 2);\n"
      "vOOB = GalaxyEventData(0, 3);\n"
      "vBad = GalaxyEventType(4);\n"
      "vBadDate = GalaxyEventDate(-1);\n",
      state);
  declare(program, {"vCount", "vType", "vDate", "vSize", "vD0", "vD2", "vOOB",
                    "vBad", "vBadDate"});
  program.run();

  check_equal(program.variable("vCount").as_int(), 1, "GalaxyEvents counts");
  check_text(program.variable("vType").as_string(),
             "PlayerSellsGoodsToPlanet", "GalaxyEventType returns the type");
  check_equal(program.variable("vDate").as_int(), 5,
              "GalaxyEventDate returns the turn");
  check_equal(program.variable("vSize").as_int(), 3,
              "GalaxyEventData without an index returns the size");
  check_equal(program.variable("vD0").as_int(), 1, "GalaxyEventData[0]");
  check_equal(program.variable("vD2").as_int(), 3, "GalaxyEventData[2]");
  check_equal(program.variable("vOOB").as_int(), 0,
              "GalaxyEventData out of range returns 0");
  check_text(program.variable("vBad").as_string(), "",
             "GalaxyEventType out of range returns an empty string");
  check_equal(program.variable("vBadDate").as_int(), 0,
              "GalaxyEventDate out of range returns 0");
}

void test_stubbed_builtins() {
  ScriptFunState state;
  make_state(state);
  Program program = make_program(
      "vItem = ItemExist(1);\n"
      "vGoods = GoodsCount(1, 1);\n"
      "PlanetSetGoods(1, 2, 3);\n"
      "vRuins = BuildRuins(1, 2);\n"
      "vRuinsCount = StarRuins(1);\n"
      "vRuins2 = StarRuins(1, 'SB');\n"
      "vDock = GetShipRuins(1);\n"
      "GoodsRuinsForBuy(1, 2);\n"
      "DecayGoods(1, 2);\n"
      "UpsurgeGoods(1, 2);\n"
      "NoTargetToShip(1, 2);\n"
      "OrderLanding(1, 2, 1);\n"
      "OrderNone(1);\n"
      "vFuel = ShipFuelLow(1);\n"
      "vHull = HullDamage(1);\n"
      "vType = ShipType(1);\n"
      "AddDialogOverride('dPB', 150);\n"
      "vDomiks = DomiksDefeated();\n",
      state);
  declare(program, {"vItem", "vGoods", "vRuins", "vRuinsCount", "vRuins2",
                    "vDock", "vFuel", "vHull", "vType", "vDomiks"});
  program.run();

  check_equal(program.variable("vItem").as_int(), 0,
              "ItemExist finds nothing in the empty cargo");
  check_equal(program.variable("vGoods").as_int(), 0,
              "GoodsCount reads the empty hold");
  check_equal(program.variable("vRuins").as_int(), 0,
              "BuildRuins rejects the non-station kind");
  check_equal(program.variable("vRuinsCount").as_int(), 0,
              "StarRuins counts no ruins in the star");
  check_equal(program.variable("vRuins2").as_int(), 0,
              "StarRuins name form finds nothing");
  check_equal(program.variable("vDock").as_int(), 0,
              "GetShipRuins reports no docking");
  check_equal(program.variable("vFuel").as_int(), 0,
              "ShipFuelLow reports the default full tank");
  check_equal(program.variable("vHull").as_int(), 0,
              "HullDamage reports the default undamaged hull");
  check_text(program.variable("vType").as_string(), "",
             "ShipType returns no type name by default");
  check_equal(program.variable("vDomiks").as_int(), 0,
              "DomiksDefeated reads the state flag");

  const std::vector<std::string> expected = {
      "ItemExist",    "GoodsCount", "PlanetSetGoods", "BuildRuins",
      "StarRuins",    "StarRuins",  "GetShipRuins",   "GoodsRuinsForBuy",
      "DecayGoods",   "UpsurgeGoods", "NoTargetToShip", "OrderLanding",
      "OrderNone",    "ShipFuelLow", "HullDamage",     "ShipType"};
  check_equal(static_cast<std::int64_t>(state.calls.size()),
              static_cast<std::int64_t>(expected.size()),
              "the state builtins are recorded in call order");
  for (std::size_t i = 0; i < expected.size() && i < state.calls.size(); ++i) {
    check_text(state.calls[i], expected[i], "state call " + std::to_string(i));
  }
  check_equal(state.CallCount("StarRuins"), 2, "CallCount aggregates");
  check_equal(state.CallCount("DomiksDefeated"), 0,
              "computed builtins are not recorded");

  check_equal(static_cast<std::int64_t>(state.dialog_overrides.size()), 1,
              "AddDialogOverride records an entry");
  if (!state.dialog_overrides.empty()) {
    check_text(ToUtf8(state.dialog_overrides[0].name), "dPB",
               "AddDialogOverride stores the dialog name");
    check_equal(state.dialog_overrides[0].priority, 150,
                "AddDialogOverride stores the priority");
  check_equal(state.dialog_overrides[0].data, 0,
              "AddDialogOverride defaults the answer data");
  }
}

void test_ship_state_builtins() {
  ScriptFunState state;
  make_state(state);
  ShipInfo* player = state.FindShip(state.player_ship);
  player->cargo.push_back(ToUtf16("Medicine"));
  player->cargo_goods[2].count = 4; // Technics, found through the goods table
  ShipInfo* target = state.FindShip(1);
  target->fuel = 5;
  target->fuel_capacity = 10;
  target->hull_points = 25;
  target->hull_weight = 100;
  ShipInfo* rounding = state.FindShip(2);
  rounding->hull_points = 1;
  rounding->hull_weight = 8;

  Program program = make_program(
      "vType = ShipType(1);\n"
      "ShipType(1, 'HeavyFreighter');\n"
      "vType2 = ShipType(1);\n"
      "ShipType(1, 'HeavyFreighter');\n"
      "vType3 = ShipType(1);\n"
      "vNilType = ShipType(0);\n"
      "ShipType(0, 'Ghost');\n"
      "vItem = ItemExist('Medicine');\n"
      "vMissing = ItemExist('Radar');\n"
      "vSlot = ItemExist('Technics');\n"
      "vEmptySlot = ItemExist('Luxury');\n"
      "vFuel = ShipFuelLow(1);\n"
      "vFuelFull = ShipFuelLow(2);\n"
      "vHull = HullDamage(1);\n"
      "vHullRounded = HullDamage(2);\n"
      "vHullIntact = HullDamage(3);\n",
      state);
  declare(program, {"vType", "vType2", "vType3", "vNilType", "vItem",
                    "vMissing", "vSlot", "vEmptySlot", "vFuel", "vFuelFull",
                    "vHull", "vHullRounded", "vHullIntact"});
  program.run();

  check_text(program.variable("vType").as_string(), "",
             "ShipType starts without a type name");
  check_text(program.variable("vType2").as_string(), "HeavyFreighter",
             "ShipType returns the recorded override");
  check_text(program.variable("vType3").as_string(), "",
             "ShipType(ship, key) clears the override that matches");
  check_text(ToUtf8(target->type_name), "",
             "the cleared override really is empty");
  check_text(program.variable("vNilType").as_string(), "",
             "ShipType tolerates a nil ship");
  check_equal(state.CallCount("ShipType"), 7, "ShipType records every call");

  check_equal(program.variable("vItem").as_int(), 1,
              "ItemExist finds an item in the player cargo");
  check_equal(program.variable("vMissing").as_int(), 0,
              "ItemExist misses an item outside the cargo");
  check_equal(program.variable("vSlot").as_int(), 1,
              "ItemExist finds a goods slot with a positive count");
  check_equal(program.variable("vEmptySlot").as_int(), 0,
              "ItemExist misses a zero-count goods slot");

  check_equal(program.variable("vFuel").as_int(), 1,
              "ShipFuelLow flags fuel below the tank capacity");
  check_equal(program.variable("vFuelFull").as_int(), 0,
              "ShipFuelLow is quiet on a full tank");
  check_equal(program.variable("vHull").as_int(), 75,
              "HullDamage reports 100 - points * 100 / weight");
  check_equal(program.variable("vHullRounded").as_int(), 88,
              "HullDamage rounds half to even like Delphi Round");
  check_equal(program.variable("vHullIntact").as_int(), 0,
              "HullDamage reports no damage without hull data");

  Program landing = make_program("OrderLanding(1, 3, 1);\n", state);
  landing.run();
  check_equal(state.FindShip(1)->landing_target, 3,
              "OrderLanding queues the landing target");
  check(state.FindShip(1)->landing_absolute,
        "OrderLanding stores the absolute flag");

  Program cancel = make_program("OrderNone(1);\n", state);
  cancel.run();
  check_equal(state.FindShip(1)->landing_target, -1,
              "OrderNone cancels the landing target");
  check(!state.FindShip(1)->landing_absolute,
        "OrderNone clears the absolute flag");

  Program relative = make_program("OrderLanding(1, 4);\n", state);
  relative.run();
  check_equal(state.FindShip(1)->landing_target, 4,
              "OrderLanding without a flag queues a relative order");
  check(!state.FindShip(1)->landing_absolute,
        "OrderLanding defaults the absolute flag to false");
}

void test_goods_builtins() {
  ScriptFunState state;
  make_state(state);
  const std::uint32_t planet = state.AddPlanet(u"Alpha");
  ShipInfo* player = state.FindShip(state.player_ship);
  player->cargo_goods[0].count = 7;

  Program program = make_program(
      "vFood = GoodsCount(5, 0);\n"
      "vMed = GoodsCount(5, 1);\n"
      "PlanetSetGoods(1, 0, 42);\n"
      "PlanetSetGoods(0, 1, 5);\n",
      state);
  declare(program, {"vFood", "vMed"});
  program.run();

  check_equal(program.variable("vFood").as_int(), 7,
              "GoodsCount reads the ship hold slot");
  check_equal(program.variable("vMed").as_int(), 0,
              "GoodsCount reads an empty hold slot");
  check_equal(state.PlanetFor(planet)->goods[0].count, 42,
              "PlanetSetGoods writes the planet goods slot");
  check_equal(state.PlanetFor(planet)->goods[1].count, 0,
              "PlanetSetGoods tolerates a nil planet");
}

void test_goods_builtins_errors() {
  ScriptFunState state;
  make_state(state);

  Program arity = make_program("v = GoodsCount(5);", state);
  declare(arity, {"v"});
  check(throws_script_error(arity),
        "GoodsCount raises on the wrong argument count");

  Program nil = make_program("v = GoodsCount(0, 0);", state);
  declare(nil, {"v"});
  check(throws_script_error(nil), "GoodsCount raises on a nil ship");

  Program range = make_program("v = GoodsCount(5, 8);", state);
  declare(range, {"v"});
  check(throws_script_error(range),
        "GoodsCount raises on an out-of-range goods index");

  Program set = make_program("PlanetSetGoods(1, 0);\n", state);
  check(throws_script_error(set),
        "PlanetSetGoods raises on the wrong argument count");

  Program buy = make_program("GoodsRuinsForBuy(1);\n", state);
  check(throws_script_error(buy),
        "GoodsRuinsForBuy raises on the wrong argument count");
}

void test_goods_ruins_for_buy() {
  ScriptFunState state;
  make_state(state);
  ShipInfo* station = state.FindShip(1);

  Program program = make_program("GoodsRuinsForBuy(1, 2);\n", state);
  program.run();

  // Technics: base stock 100, minimum price 62.  The station random state
  // starts at 0, so the 0.9..1.1 price factor rolls 1.066 and the 1..11
  // restock roll 10 - a deterministic restock of BaseStock div 10 + 1.
  const PlanetGoodsSlot& goods = station->shop_goods[2];
  check(std::fabs(goods.price_state - 66.092f) < 0.001f,
        "GoodsRuinsForBuy prices near the market minimum");
  check_equal(goods.purchase_price, 66,
              "GoodsRuinsForBuy rounds the purchase price");
  check_equal(goods.base_sale_price, 64,
              "GoodsRuinsForBuy derives the sale price");
  check_equal(goods.count, 11,
              "GoodsRuinsForBuy never restocks below BaseStock div 10 + 1");
  check_equal(station->random_state, 4525794u,
              "GoodsRuinsForBuy steps the station random state twice");
}

void test_decay_and_surge_goods() {
  ScriptFunState state;
  make_state(state);
  const std::uint32_t planet = state.AddPlanet(u"Alpha");
  // Food: base stock 300, minimum price 17, maximum price 43.
  PlanetGoodsSlot& goods = state.PlanetFor(planet)->goods[0];
  goods.count = 200;

  Program decay = make_program("DecayGoods(1, 0);\n", state);
  decay.run();
  check_equal(goods.count, 30,
              "DecayGoods clamps the stock to BaseStock div 10");
  check_equal(goods.purchase_price, 43,
              "DecayGoods prices at the market maximum");
  check_equal(goods.base_sale_price, 41,
              "DecayGoods derives the sale price");
  check_equal(goods.scarcity_ticks, 30,
              "DecayGoods starts a 30 tick scarcity event");
  check_equal(goods.surplus_ticks, 0, "DecayGoods clears the surplus event");

  Program surge = make_program("UpsurgeGoods(1, 0);\n", state);
  surge.run();
  check_equal(goods.count, 90,
              "UpsurgeGoods raises the stock towards BaseStock div 5");
  check_equal(goods.purchase_price, 17,
              "UpsurgeGoods prices at the market minimum");
  check_equal(goods.base_sale_price, 16,
              "UpsurgeGoods derives the sale price");
  check_equal(goods.surplus_ticks, 30,
              "UpsurgeGoods starts a 30 tick surplus event");
  check_equal(goods.scarcity_ticks, 0, "UpsurgeGoods clears the scarcity event");

  Program noop = make_program("DecayGoods(5, 0);\n", state);
  noop.run();
  check_equal(goods.count, 90, "DecayGoods ignores a non-planet object");

  Program arity = make_program("UpsurgeGoods(1, 0, 9);\n", state);
  check(throws_script_error(arity),
        "UpsurgeGoods raises on the wrong argument count");
}

void test_no_target_to_ship() {
  ScriptFunState state;
  make_state(state);
  ShipInfo* player = state.FindShip(state.player_ship);
  player->targeting_restriction = 5;

  Program program = make_program(
      "vGet = NoTargetToShip(5);\n"
      "NoTargetToShip(5, 2);\n"
      "vGet2 = NoTargetToShip(5);\n"
      "vNil = NoTargetToShip(0, 3);\n",
      state);
  declare(program, {"vGet", "vGet2", "vNil"});
  program.run();

  check_equal(program.variable("vGet").as_int(), 5,
              "NoTargetToShip reads the targeting restriction");
  check_equal(player->targeting_restriction, 2,
              "NoTargetToShip(ship, value) sets the restriction");
  check_equal(program.variable("vGet2").as_int(), 2,
              "NoTargetToShip reads the updated restriction");
  check_equal(program.variable("vNil").as_int(), 0,
              "NoTargetToShip tolerates a nil ship");
  check_equal(state.CallCount("NoTargetToShip"), 4,
              "NoTargetToShip records every call");
}

void test_ruins_builtins() {
  ScriptFunState state;
  make_state(state);

  Program program = make_program(
      "vNilStar = BuildRuins(0, 6);\n"
      "vBadKind = BuildRuins(1, 5);\n"
      "vStation = BuildRuins(1, 6);\n"
      "vCustom = BuildRuins(1, 13);\n"
      "vCount = StarRuins(1);\n"
      "vByIndex = StarRuins(1, 1);\n"
      "vMissing = StarRuins(1, 7);\n"
      "vNilStar2 = StarRuins(0);\n",
      state);
  declare(program, {"vNilStar", "vBadKind", "vStation", "vCustom", "vCount",
                    "vByIndex", "vMissing", "vNilStar2"});
  program.run();

  check_equal(program.variable("vNilStar").as_int(), 0,
              "BuildRuins returns the nil ship id for a nil star");
  check_equal(program.variable("vBadKind").as_int(), 0,
              "BuildRuins rejects a kind outside the station range");
  check_equal(program.variable("vStation").as_int(), 8,
              "BuildRuins returns the new station ship id");
  check_equal(program.variable("vCustom").as_int(), 9,
              "BuildRuins builds a second station");
  check_equal(program.variable("vCount").as_int(), 2,
              "StarRuins counts the star's ruin ships");
  check_equal(program.variable("vByIndex").as_int(), 9,
              "StarRuins(index) picks the ruin by position");
  check_equal(program.variable("vMissing").as_int(), 0,
              "StarRuins(index) misses past the last ruin");
  check_equal(program.variable("vNilStar2").as_int(), 0,
              "StarRuins leaves the nil star result alone");

  check(state.ships[7].is_ruins, "the first station is marked as a ruin");
  check_equal(state.ships[7].type_id, 6,
              "the ranger-center station keeps its type id");
  check_equal(state.ships[7].star, 1, "the station joins the star");
  check_equal(state.ships[8].type_id, 6,
              "station_custom inherits the ranger-center type id");

  // The name form matches the type name override first, then the ship type
  // table; ship 8 overrides 'SB' here, so 'RangerCenter' falls through to
  // the table match on ship 9.
  Program named = make_program(
      "ShipType(8, 'SB');\n"
      "vFound = StarRuins(1, 'SB');\n"
      "vGone = StarRuins(1, 'XX');\n",
      state);
  declare(named, {"vFound", "vGone"});
  named.run();
  check_equal(named.variable("vFound").as_int(), 8,
              "StarRuins(name) finds the type name override");
  check_equal(named.variable("vGone").as_int(), 0,
              "StarRuins(name) misses an unknown name");

  for (int i = 0; i < 7; ++i) {
    state.ship_type_names.push_back(u"");
  }
  state.ship_type_names[6] = u"RangerCenter";
  Program typed = make_program(
      "vFound = StarRuins(1, 'RangerCenter');\n", state);
  declare(typed, {"vFound"});
  typed.run();
  check_equal(typed.variable("vFound").as_int(), 9,
              "StarRuins(name) falls back to the ship type table");

  // GetShipRuins answers with the saved docking for the player's ruins
  // proxy and with Ship.DockedTo otherwise.
  state.ruins_proxy = 3;
  state.ruins_saved_docked_to = 7;
  state.ships[2].docked_to = 9;
  state.ships[3].docked_to = 11;
  Program dock = make_program(
      "vProxy = GetShipRuins(3);\n"
      "vOther = GetShipRuins(4);\n"
      "vNil = GetShipRuins(0);\n",
      state);
  declare(dock, {"vProxy", "vOther", "vNil"});
  dock.run();
  check_equal(dock.variable("vProxy").as_int(), 7,
              "GetShipRuins returns the saved docking for the ruins proxy");
  check_equal(dock.variable("vOther").as_int(), 11,
              "GetShipRuins returns the docking of another ship");
  check_equal(dock.variable("vNil").as_int(), 0,
              "GetShipRuins tolerates a nil ship");
}

void test_ship_state_builtins_errors() {
  ScriptFunState state;
  make_state(state);

  ScriptFunState bare;
  Program item_bare = make_program("v = ItemExist('x');", bare);
  declare(item_bare, {"v"});
  item_bare.run();
  check_equal(item_bare.variable("v").as_int(), 0,
              "ItemExist without a player ship finds nothing");

  ScriptFunState fuel_state;
  make_state(fuel_state);
  Program nil_fuel = make_program("v = ShipFuelLow(0);", fuel_state);
  declare(nil_fuel, {"v"});
  check(throws_script_error(nil_fuel), "ShipFuelLow raises on a nil ship");

  Program nil_hull = make_program("v = HullDamage(0);", fuel_state);
  declare(nil_hull, {"v"});
  check(throws_script_error(nil_hull), "HullDamage raises on a nil ship");

  Program nil_order = make_program("OrderLanding(0, 3);\nOrderNone(0);\n",
                                   fuel_state);
  nil_order.run();
  check_equal(fuel_state.CallCount("OrderLanding"), 1,
              "OrderLanding records a nil ship call");
  check_equal(fuel_state.CallCount("OrderNone"), 1,
              "OrderNone records a nil ship call");
}

void test_ct_and_count_in() {
  ScriptFunState state;
  make_state(state);
  ShipInfo* ship = state.FindShip(1);
  ship->star = 3;
  Program program = make_program(
      "vText = CT(\"Script.MS_Begin.64\");\n"
      "vClr = CT(\"<clr>x<clrEnd>\");\n"
      "vIn = CountIn(0, 3);\n"
      "vInOther = CountIn(0, 4);\n"
      "vInNil = CountIn(0, 0);\n",
      state);
  declare(program, {"vText", "vClr", "vIn", "vInOther", "vInNil"});
  program.run();

  check_text(program.variable("vText").as_string(), "Script.MS_Begin.64",
             "CT returns the localized key");
  check_text(program.variable("vClr").as_string(),
             "<color=255,240,100>x</color>",
             "CT expands the colour shortcuts");
  check_equal(program.variable("vIn").as_int(), 1,
              "CountIn(group, star) matches the ship star");
  check_equal(program.variable("vInOther").as_int(), 0,
              "CountIn(group, star) rejects another star");
  check_equal(program.variable("vInNil").as_int(), 0,
              "CountIn with a nil location finds nothing");
}

void test_ms_begin_init() {
  const ScriptDefinition definition = load_fixture("MS_Begin.scr");
  check_equal(definition.version, 6, "MS_Begin.scr decodes as version 6");
  ScriptFunState state;
  make_state(state);
  bind_definition_groups(state, definition);
  Program program = make_program(ToUtf8(definition.init_code), state);
  seed_variables(program, definition);
  program.run();

  check_equal(program.variable("vSBId").as_int(), 2,
              "MS_Begin init stores the grSB ship id");
  check_equal(program.variable("tStart").as_int(), 0,
              "MS_Begin init stores the current turn");
  check(state.ships[1].in_space == false,
        "MS_Begin init takes the grSB ship out of normal space");
  check(state.ships[0].in_space == true,
        "MS_Begin init leaves the other ships alone");
}

void test_ms_begin_turn_tips() {
  const ScriptDefinition definition = load_fixture("MS_Begin.scr");
  ScriptFunState state;
  const std::uint32_t player = make_state(state);
  bind_definition_groups(state, definition);
  state.turn = 10;
  state.ShipFor(player)->planet = 7;
  Program program = make_program(ToUtf8(definition.turn_code), state);
  seed_variables(program, definition);
  program.variables()["MS_Begin_GoSB"] = Value::from_int(0);
  program.variables()["playerPlanet"] = Value::from_dword(7);
  program.variables()["dFlyQuestBegin"] = Value::from_int(1);
  program.run();

  check_equal(state.TipState(5) ? 1 : 0, 1,
              "MS_Begin turn shows tip 5 on the home planet");
  check_equal(state.TipState(3) ? 1 : 0, 1,
              "MS_Begin turn shows tip 3 in normal space");
  check_equal(state.TipState(4) ? 1 : 0, 1,
              "MS_Begin turn shows tip 4 together with tip 3");
  check_equal(state.TipState(13) ? 1 : 0, 0,
              "MS_Begin turn skips tip 13 without dJumpQuestBegin");
  check_equal(state.TipState(8) ? 1 : 0, 0,
              "MS_Begin turn skips tip 8 without the asteroid quest");
  check_equal(state.TipState(12) ? 1 : 0, 0,
              "MS_Begin turn skips tip 12 without dJumpQuestBegin");
  check_equal(state.TipState(10) ? 1 : 0, 0,
              "MS_Begin turn skips tip 10 without dAsteroidQuestBegin");
}

void test_ms_begin_turn_go_sb() {
  const ScriptDefinition definition = load_fixture("MS_Begin.scr");
  ScriptFunState state;
  make_state(state);
  bind_definition_groups(state, definition);
  EtherEntry entry;
  entry.key = ToUtf16("7B7EC91E-40D2-43A8-9DCC-085A81303549");
  entry.kind = 3;
  state.ethers.push_back(entry);
  Program program = make_program(ToUtf8(definition.turn_code), state);
  seed_variables(program, definition);
  program.variables()["MS_Begin_GoSB"] = Value::from_int(1);
  program.run();

  check(state.ships[0].in_space == false,
        "MS_Begin_GoSB takes grRC out of normal space");
  check(state.ships[2].in_space == false,
        "MS_Begin_GoSB takes grMC out of normal space");
  check(state.ships[4].in_space == false,
        "MS_Begin_GoSB takes grPlayer out of normal space");
  check(state.ships[5].in_space == false,
        "MS_Begin_GoSB takes grPartner out of normal space");
  check(state.ships[1].in_space == true,
        "MS_Begin_GoSB leaves grSB alone");
  check(state.ships[3].destroyed, "MS_Begin_GoSB queues grDron for destruction");
  check(state.ships[6].destroyed,
        "MS_Begin_GoSB queues the fake asteroid for destruction");
  check_equal(static_cast<std::int64_t>(state.ethers.size()), 0,
              "MS_Begin_GoSB deletes the SuperBridge bubble");
}

void test_ms_begin_dialogs() {
  const ScriptDefinition definition = load_fixture("MS_Begin.scr");
  ScriptFunState state;
  make_state(state);
  bind_definition_groups(state, definition);

  Program greeting = make_program(ToUtf8(definition.dialogs[0].code), state);
  seed_variables(greeting, definition);
  greeting.variables()["MS_Begin_FirstOk"] = Value::from_int(0);
  greeting.run();
  check(state.skip_greeting, "dRC calls SkipGreeting");
  check_equal(state.dialog_index, 0, "dRC switches to dialog 0");

  ScriptFunState other;
  make_state(other);
  bind_definition_groups(other, definition);
  Program drone = make_program(ToUtf8(definition.dialogs[5].code), other);
  seed_variables(drone, definition);
  drone.run();
  check_equal(other.dialog_index, 18, "dDron switches to dialog 18");

  ScriptFunState third;
  make_state(third);
  bind_definition_groups(third, definition);
  Program planet_player =
      make_program(ToUtf8(definition.dialogs[1].code), third);
  seed_variables(planet_player, definition);
  third.dialog_index = 42;
  planet_player.run();
  check_equal(third.dialog_index, 42,
              "dPlanetPlayer with every quest flag cleared changes nothing");
}

void test_ms_begin_messages() {
  const ScriptDefinition definition = load_fixture("MS_Begin.scr");
  ScriptFunState state;
  make_state(state);
  bind_definition_groups(state, definition);
  // Message 1 is the first one whose code only calls bound builtins.
  Program message = make_program(ToUtf8(definition.dialog_messages[1].code),
                                 state);
  seed_variables(message, definition);
  message.run();

  const std::vector<std::string> expected = {
      "DText:Script.MS_Begin.65", "DAdd:1", "DAdd:2"};
  check_equal(static_cast<std::int64_t>(state.dialog_log.size()),
              static_cast<std::int64_t>(expected.size()),
              "MS_Begin message 1 logs every D* call");
  for (std::size_t i = 0; i < expected.size() && i < state.dialog_log.size();
       ++i) {
    check_text(ToUtf8(state.dialog_log[i]), expected[i],
               "MS_Begin message 1 entry " + std::to_string(i));
  }
}

// Every MS_Begin state program runs against the quest flags the campaign
// would have set; EndState drives the two observable branches (the P-chain
// ChangeState calls and the StateJump ship-out).
void test_ms_begin_states() {
  const ScriptDefinition definition = load_fixture("MS_Begin.scr");
  check_equal(static_cast<std::int64_t>(definition.states.size()), 15,
              "MS_Begin.scr decodes 15 states");

  for (const int end_state : {0, 1}) {
    const std::string pass = end_state == 0 ? "EndState=0" : "EndState=1";
    ScriptFunState state;
    const std::uint32_t player = make_state(state);
    bind_definition_groups(state, definition);
    std::size_t executed = 0;
    for (const auto& script_state : definition.states) {
      Program program = make_program(state_source(script_state), state);
      seed_variables(program, definition);
      declare(program, {"EndState", "CurShip"});
      program.variables()["EndState"] = Value::from_int(end_state);
      program.variables()["dKillQuestBegin"] = Value::from_int(1);
      program.variables()["dKillQuestTalkOk"] = Value::from_int(1);
      program.variables()["dKillQuestPartnerOk"] = Value::from_int(1);
      check(!throws_script_error(program),
            pass + ": state " + ToUtf8(script_state.name) + " runs");
      ++executed;
    }
    check_equal(static_cast<std::int64_t>(executed), 15,
                pass + ": every state runs without an error");

    if (end_state == 0) {
      check_equal(state.current_state, 9,
                  "EndState=0 ends in StateFollow (the last ChangeState)");
      check_equal(state.CallCount("NoTargetToShip"), 1,
                  "EndState=0 records the PartnerLanding order only");
      check(state.ShipFor(player)->in_space,
            "EndState=0 keeps the player ship in normal space");
    } else {
      check_equal(state.current_state, 3,
                  "EndState=1 ends in StateP5 (the last ChangeState)");
      check_equal(state.CallCount("NoTargetToShip"), 2,
                  "EndState=1 records the PartnerLanding and StateJump orders");
      check(!state.ShipFor(player)->in_space,
            "EndState=1 ships the player out through StateJump");
    }
  }
}

void test_ms_begin_turn_goods_and_ruins() {
  const ScriptDefinition definition = load_fixture("MS_Begin.scr");
  ScriptFunState state;
  make_state(state);
  bind_definition_groups(state, definition);
  const std::uint32_t planet = state.AddPlanet(u"Alpha");
  state.PlanetFor(planet)->goods[1].count = 5;
  Program station =
      make_program("vS = BuildRuins(1, 6);\nShipType(vS, 'SB');\n", state);
  declare(station, {"vS"});
  station.run();

  Program program = make_program(ToUtf8(definition.turn_code), state);
  seed_variables(program, definition);
  program.variables()["MS_Begin_GoSB"] = Value::from_int(0);
  program.variables()["otherPlanet"] = Value::from_dword(planet);
  program.variables()["playerStar"] = Value::from_dword(1);
  program.variables()["ast_damaged"] = Value::from_int(1);
  program.variables()["dGoodsQuestBegin"] = Value::from_int(1);
  program.run();

  check_equal(state.PlanetFor(planet)->goods[1].count, 0,
              "MS_Begin turn zeros the goods quest planet stock");
  check_equal(state.CallCount("StarRuins"), 3,
              "MS_Begin turn probes the star for the SuperBridge three times");
  check_equal(state.FindShip(7)->landing_target,
              static_cast<int>(state.ships[7].handle),
              "MS_Begin turn lands the fake asteroid on the SuperBridge ruins");
  check(state.FindShip(7)->landing_absolute,
        "MS_Begin turn queues an absolute landing order");
}

void test_ms_begin_states_no_target() {
  const ScriptDefinition definition = load_fixture("MS_Begin.scr");
  ScriptFunState state;
  const std::uint32_t player = make_state(state);
  bind_definition_groups(state, definition);

  Program landing = make_program(state_source(definition.states[7]), state);
  seed_variables(landing, definition);
  declare(landing, {"CurShip"});
  landing.variables()["CurShip"] = Value::from_dword(player);
  landing.variables()["dKillQuestBegin"] = Value::from_int(1);
  landing.run();
  check_equal(state.FindShip(player)->targeting_restriction, 2,
              "MS_Begin PartnerLanding restricts the targeting");

  Program jump = make_program(state_source(definition.states[9]), state);
  seed_variables(jump, definition);
  declare(jump, {"CurShip"});
  jump.variables()["CurShip"] = Value::from_dword(player);
  jump.variables()["EndState"] = Value::from_int(1);
  jump.run();
  check_equal(state.FindShip(player)->targeting_restriction, 0,
              "MS_Begin StateJump clears the targeting restriction");
  check(!state.ShipFor(player)->in_space,
        "MS_Begin StateJump ships the player out");
}

void test_ms_pb() {
  const ScriptDefinition definition = load_fixture("MS_PB.scr");
  check_equal(definition.version, 6, "MS_PB.scr decodes as version 6");
  check_equal(static_cast<std::int64_t>(definition.states.size()), 1,
              "MS_PB.scr decodes one state");
  check_text(ToUtf8(definition.states[0].name), "StateNew",
             "MS_PB StateNew decodes");
  ScriptFunState new_state;
  new_state.AddShip(u"Player");
  new_state.player_ship = 1;
  Program state_new =
      make_program(state_source(definition.states[0]), new_state);
  seed_variables(state_new, definition);
  check(!throws_script_error(state_new), "MS_PB StateNew runs without errors");

  ScriptFunState state;
  state.AddShip(u"Player");
  state.player_ship = 1;
  state.ships[0].money = 600;
  state.domiks_defeated = 1;

  Program turn = make_program(ToUtf8(definition.turn_code), state);
  seed_variables(turn, definition);
  declare(turn, {"MS_PB_DialogOk"});
  turn.run();
  check(state.ships[0].in_space == false,
        "MS_PB turn ships the player out when the Domiks are defeated");

  ScriptFunState dialog_state;
  dialog_state.AddShip(u"Player");
  dialog_state.player_ship = 1;
  Program dialog = make_program(ToUtf8(definition.dialogs[0].code),
                                dialog_state);
  seed_variables(dialog, definition);
  dialog.run();
  check_equal(dialog_state.dialog_index, 0, "dPB switches to dialog 0");

  ScriptFunState message_state;
  message_state.AddShip(u"Player");
  message_state.player_ship = 1;
  message_state.ships[0].money = 600;
  Program message = make_program(ToUtf8(definition.dialog_messages[1].code),
                                 message_state);
  seed_variables(message, definition);
  message.run();
  // CT has no language table, so the key comes back verbatim and carries no
  // <0> placeholder for Format to colour.
  const std::vector<std::string> expected = {"DText:Script.MS_PB.16",
                                             "DAdd:1"};
  check_equal(static_cast<std::int64_t>(message_state.dialog_log.size()),
              static_cast<std::int64_t>(expected.size()),
              "MS_PB message 1 logs the affordable branch only");
  for (std::size_t i = 0; i < expected.size() &&
                     i < message_state.dialog_log.size();
       ++i) {
    check_text(ToUtf8(message_state.dialog_log[i]), expected[i],
               "MS_PB message 1 entry " + std::to_string(i));
  }

  ScriptFunState answer_state;
  answer_state.AddShip(u"Player");
  answer_state.player_ship = 1;
  answer_state.ships[0].money = 600;
  Program answer = make_program(
      ToUtf8(definition.dialog_answers[0].answer_code) + "\n" +
          ToUtf8(definition.dialog_answers[1].action_code),
      answer_state);
  seed_variables(answer, definition);
  declare(answer, {"MS_PB_DialogOk"});
  answer.run();
  check_equal(answer_state.ships[0].money, 100,
              "MS_PB answer 1 charges info_cost");
  check_equal(static_cast<std::int64_t>(answer_state.sounds.size()), 1,
              "MS_PB answer 1 plays a sound");
  check_text(ToUtf8(answer_state.sounds[0]), "Sound.Buy",
             "MS_PB answer 1 plays Sound.Buy");
  check_equal(answer.variables()["MS_PB_DialogOk"].as_int(), 1,
              "MS_PB answer 1 sets MS_PB_DialogOk");
  check(answer_state.ships[0].in_space == false,
        "MS_PB answer 1 ships the player out");
  check_equal(answer_state.dialog_index, 2, "MS_PB answer 1 changes the dialog");
  check_equal(answer_state.CallCount("ShipType"), 0,
              "the answer code records no stub call");

  ScriptFunState aux_state;
  aux_state.AddShip(u"Player");
  aux_state.player_ship = 1;
  Program aux = make_program(ToUtf8(definition.auxiliary_code), aux_state);
  seed_variables(aux, definition);
  declare(aux, {"MS_PB_DialogOk"});
  aux.run();
  check_equal(static_cast<std::int64_t>(aux_state.dialog_overrides.size()), 0,
              "MS_PB auxiliary code skips the override without ruins");
  check_equal(aux_state.CallCount("GetShipRuins"), 1,
              "MS_PB auxiliary code calls GetShipRuins once");
}

void test_program_and_hyperspace_builtins() {
  ScriptFunState state;
  const std::uint32_t player = make_state(state);
  state.ships[0].in_hyperspace = true;
  state.ships[0].docked_to = 2;
  state.ships[1].in_hyperspace = false;
  state.ships[0].absolute_script_order = 2;

  Program program = make_program(
      "vHas = HaveProgramm(0);\n"
      "SetProgramm(0, 1);\n"
      "vHasAfter = HaveProgramm(0);\n"
      "vNegative = SetProgramm(-1, 3);\n"
      "vHyperspace = ShipInHyperSpace(1);\n"
      "vDocked = ShipInHyperSpace(1, 1);\n"
      "vInScript = ShipInScript(1);\n"
      "vLock = OrderLock(1);\n"
      "OrderLock(1, 5);\n"
      "vLockAfter = OrderLock(1);\n"
      "OrderJump(1, 2);\n"
      "EtherIdAdd('Bubble');\n",
      state);
  declare(program, {"vHas", "vHasAfter", "vNegative", "vHyperspace",
                    "vDocked", "vInScript", "vLock", "vLockAfter"});
  program.run();

  check_equal(program.variable("vHas").as_int(), 0,
              "HaveProgramm is false without a program count");
  check_equal(program.variable("vHasAfter").as_int(), 1,
              "SetProgramm installs the program");
  check_equal(state.ShipFor(player)->program_counts[0], 1,
              "SetProgramm writes ProgramCounts");
  check_equal(program.variable("vNegative").as_int(), 0,
              "SetProgramm ignores a negative index");
  check_equal(program.variable("vHyperspace").as_int(), 1,
              "ShipInHyperSpace reports the ship's own state");
  check_equal(program.variable("vDocked").as_int(), 0,
              "ShipInHyperSpace(1) follows DockedTo");
  check_equal(program.variable("vInScript").as_int(), 1,
              "ShipInScript sees the queued absolute order");
  check_equal(program.variable("vLock").as_int(), 2,
              "OrderLock reads AbsoluteScriptOrder");
  check_equal(program.variable("vLockAfter").as_int(), 5,
              "OrderLock writes AbsoluteScriptOrder");
  check_equal(state.ships[0].star, 2, "OrderJump retargets the ship");
  check_equal(state.ships[0].planet, -1, "OrderJump leaves the planet");
  check(state.ships[0].in_space == false, "OrderJump leaves normal space");
  check_equal(static_cast<std::int64_t>(state.ethers.size()), 1,
              "EtherIdAdd appends one ether");
  check_text(ToUtf8(state.ethers[0].key), "Bubble",
             "EtherIdAdd stores the key");
}

void test_partner_relation_and_lock_builtins() {
  ScriptFunState state;
  make_state(state);
  state.ships[0].partner = 7;
  state.ships[0].partnership_days = 4;
  state.ships[0].pirate_rank = 3;
  state.turn = 7;
  const std::uint32_t planet = state.AddPlanet(u"Rock");
  state.PlanetFor(planet)->star = 1;

  const std::string source =
      std::string("vPartner = ShipIsPartner(1);\n"
      "vDays = ShipIsPartner(1, 1);\n"
      "ShipSetPartner(1, 3, 4);\n"
      "vRelation = RelationToRanger(1, 2);\n"
      "RelationToRanger(1, 2, 55);\n"
      "vRelationAfter = RelationToRanger(1, 2);\n"
      "RelationToRanger(%u, 0, 200);\n"
      "vClamped = RelationToRanger(%u, 0);\n"
      "RelationToRanger(1, 1, -5);\n"
      "vNegative = RelationToRanger(1, 1);\n"
      "vRank = GetShipPirateRank(1);\n"
      "vClan = PlanetPirateClan();\n"
      "vCoalition = CoalitionDefeated();\n"
      "CoalitionDefeated(1);\n"
      "vCoalitionAfter = CoalitionDefeated();\n"
      "vRandom = Rnd(5, 5);\n"
      "vRobot = RobotSupport();\n"
      "vNoDrop = NoDropToShip(1);\n"
      "NoDropToShip(1, 1);\n"
      "vNoDropAfter = NoDropToShip(1);\n"
      "vScan = NoScanToShip();\n"
      "NoScanToShip(1);\n"
      "vScanShip = NoScanToShip(1);\n"
      "NoScanToShip(1, 1);\n"
      "vScanShipAfter = NoScanToShip(1);\n"
      "vX = CoordX(1);\n"
      "CoordX(1, 7);\n"
      "vXAfter = CoordX(1);\n"
      "ShipSetCoords(1, 8, 9);\n"
      "vY = CoordY(1);\n"
      "vType = ShipTypeN(1);\n");
  // RelationToRanger takes the planet handle, which AddPlanet returned.
  char buffer[4096];
  const int written = std::snprintf(buffer, sizeof(buffer), source.c_str(),
                                    static_cast<unsigned int>(planet),
                                    static_cast<unsigned int>(planet));
  check(written > 0 && static_cast<std::size_t>(written) < sizeof(buffer),
        "the RelationToRanger snippet fits the formatted buffer");
  Program built = make_program(buffer, state);
  declare(built, {"vPartner", "vDays", "vRelation", "vRelationAfter",
                  "vClamped", "vNegative", "vRank", "vClan", "vCoalition",
                  "vCoalitionAfter", "vRandom", "vRobot", "vNoDrop",
                  "vNoDropAfter", "vScan", "vScanShip", "vScanShipAfter",
                  "vX", "vXAfter", "vY", "vType"});
  built.run();

  check_equal(built.variable("vPartner").as_int(), 7,
              "ShipIsPartner reports PartnerShip");
  check_equal(built.variable("vDays").as_int(), 4,
              "ShipIsPartner(1) reports the partnership days");
  check_equal(state.ships[0].partner, 3, "ShipSetPartner replaces the partner");
  check_equal(state.ships[0].partnership_days, 4,
              "ShipSetPartner stores the partnership days");
  check_equal(built.variable("vRelation").as_int(), 0,
              "RelationToRanger starts neutral");
  check_equal(built.variable("vRelationAfter").as_int(), 55,
              "RelationToRanger writes the relation");
  check_equal(built.variable("vClamped").as_int(), 100,
              "RelationToRanger clamps above 100");
  check_equal(built.variable("vNegative").as_int(), 0,
              "RelationToRanger clamps below 0");
  check_equal(built.variable("vRank").as_int(), 3,
              "GetShipPirateRank reports PirateRank");
  check_equal(built.variable("vClan").as_int(), 0,
              "PlanetPirateClan reports the unset main pirate planet");
  check_equal(built.variable("vCoalition").as_int(), 0,
              "CoalitionDefeated starts false");
  check_equal(built.variable("vCoalitionAfter").as_int(), 1,
              "CoalitionDefeated(1) stamps the turn");
  check_equal(state.coalition_defeated_turn, 7,
              "CoalitionDefeated stores the current turn");
  check_equal(built.variable("vRandom").as_int(), 5,
              "Rnd(5, 5) has a single value");
  check_equal(built.variable("vRobot").as_int(), 0,
              "RobotSupport reports the unset interface");
  check_equal(built.variable("vNoDrop").as_int(), 0,
              "NoDropToShip starts false");
  check_equal(built.variable("vNoDropAfter").as_int(), 1,
              "NoDropToShip writes Ship.NoDrop");
  check_equal(built.variable("vScan").as_int(), 0,
              "NoScanToShip() reads the player lock");
  check_equal(built.variable("vScanShip").as_int(), 0,
              "NoScanToShip(ship) reads the ship flag");
  check_equal(built.variable("vScanShipAfter").as_int(), 1,
              "NoScanToShip(ship, 1) writes the ship flag");
  check_equal(built.variable("vX").as_int(), 0, "CoordX starts at 0");
  check_equal(built.variable("vXAfter").as_int(), 7,
              "CoordX(ship, x) moves the ship");
  check_equal(built.variable("vY").as_int(), 9,
              "ShipSetCoords moves the ship");
  check_equal(built.variable("vType").as_int(), 0,
              "ShipTypeN reports the unset type id");
  check_equal(static_cast<std::int64_t>(state.ships[0].ranger_relations.size()),
              3, "RelationToRanger grows the relation table");
}

void test_galaxy_lookup_builtins() {
  ScriptFunState state;
  make_state(state);
  const std::uint32_t star = state.AddStar(u"Altair", 10, 20);
  state.AddStar(u"Zeta", 30, 40);
  const std::uint32_t planet = state.AddPlanet(u"Rock");
  state.PlanetFor(planet)->star = static_cast<std::int32_t>(star);
  state.PlanetFor(planet)->owner = 6;
  const std::uint32_t owned = state.AddPlanet(u"Home");
  state.PlanetFor(owned)->star = static_cast<std::int32_t>(star);
  state.PlanetFor(owned)->owner = 1;
  state.ships[0].star = static_cast<std::int32_t>(star);
  state.ships[0].type_id = 4;

  Program program = make_program(
      "vFirst = GalaxyStar(0);\n"
      "vSecond = GalaxyStar(1);\n"
      "vMissing = GalaxyStar(9);\n"
      "vNextId = GalaxyShipId();\n"
      "vShips = StarShips(vFirst);\n"
      "vShipAt = StarShips(vFirst, 0);\n"
      "vShipMissing = StarShips(vFirst, 5);\n"
      "vToStar = PlanetToStar(1);\n"
      "vNear = NearCivilPlanet(1);\n"
      "vById = IdToShip(3);\n"
      "vPlanetById = IdToPlanet(2);\n"
      "vPlanetMissing = IdToPlanet(9);\n"
      "ShipDestroyType(4);\n",
      state);
  declare(program, {"vFirst", "vSecond", "vMissing", "vNextId", "vShips",
                    "vShipAt", "vShipMissing", "vToStar", "vNear", "vById",
                    "vPlanetById", "vPlanetMissing"});
  program.run();

  check_equal(program.variable("vFirst").as_int(), static_cast<int>(star),
              "GalaxyStar returns the first star handle");
  check_equal(program.variable("vSecond").as_int(), static_cast<int>(star) + 1,
              "GalaxyStar returns the second star handle");
  check_equal(program.variable("vMissing").as_int(), 0,
              "GalaxyStar returns nil past the end");
  check_equal(program.variable("vNextId").as_int(),
              static_cast<int>(state.next_ship_id),
              "GalaxyShipId reports the next ship id");
  check_equal(program.variable("vShips").as_int(), 1,
              "StarShips counts the ships of a star");
  check_equal(program.variable("vShipAt").as_int(), 1,
              "StarShips(index) returns the ship handle");
  check_equal(program.variable("vShipMissing").as_int(), 0,
              "StarShips returns nil past the end");
  check_equal(program.variable("vToStar").as_int(), static_cast<int>(star),
              "PlanetToStar reports the orbiting star");
  check_equal(program.variable("vNear").as_int(), static_cast<int>(owned),
              "NearCivilPlanet skips the uninhabited planet");
  check_equal(program.variable("vById").as_int(), 3,
              "IdToShip finds the ship by its galaxy id");
  check_equal(program.variable("vPlanetById").as_int(),
              static_cast<int>(owned),
              "IdToPlanet finds the planet by its galaxy id");
  check_equal(program.variable("vPlanetMissing").as_int(), 0,
              "IdToPlanet returns nil for an unknown id");
  check(state.ships[0].destroy_queued, "ShipDestroyType queues the match");
  check(!state.ships[1].destroy_queued, "ShipDestroyType skips other types");
}

// D29: the galaxy, planet, star and ship accessors the mission scripts read
// instead of computing the values themselves.  Every binding here answers from
// a field the port keeps, so the test drives each one through a read, a write
// and the nil-argument path the original takes.
void test_galaxy_accessor_builtins() {
  ScriptFunState state;
  make_state(state);
  const std::uint32_t star = state.AddStar(u"Altair", 10, 20);
  state.AddStar(u"Zeta", 30, 40);
  const std::uint32_t home = state.AddPlanet(u"Home");
  state.PlanetFor(home)->star = static_cast<std::int32_t>(star);
  state.PlanetFor(home)->owner = 1;
  const std::uint32_t rock = state.AddPlanet(u"Rock");
  // Ship 4 joins group 0 so the group holds two ships, and ship 3 becomes a
  // pirate whose OwnerId the clan counters have to follow.
  state.SetGroupShip(0, 4);
  state.ships[2].type_id = 3;  // stPirate
  state.ships[2].speed = 42;
  state.galaxy_tech_level = 7;
  state.pending_dock_dialogue = 2;

  Program program = make_program(
      "vG0 = GroupShip(0, 0);\n"
      "vG1 = GroupShip(0, 1);\n"
      "vG2 = GroupShip(0, 2);\n"
      "GroupSetBad(0, 5);\n"
      "vBad1 = ShipGetBad(1);\n"
      "vBad4 = ShipGetBad(4);\n"
      "ShipSetBad(1, 0);\n"
      "vBadCleared = ShipGetBad(1);\n"
      "vNilBad = ShipGetBad(0);\n"
      "vSpeed = ShipSpeed(3);\n"
      "vOwner = ShipOwner(1);\n"
      "ShipOwner(1, 7);\n"
      "vOwner2 = ShipOwner(1);\n"
      "vNilOwner = ShipOwner(0);\n"
      "vGetOwner = GetOwner(1);\n"
      "vClan0 = ShipOwner(3);\n"
      "ShipOwner(3, 7);\n"
      "vClan1 = ShipOwner(3);\n"
      "ShipOwner(3, 0);\n"
      "vClan2 = ShipOwner(3);\n"
      "vPlanetOwner = PlanetOwner(home);\n"
      "PlanetOwner(home, 7);\n"
      "vPlanetOwner2 = PlanetOwner(home);\n"
      "vPlanetRace = PlanetRace(rock);\n"
      "PlanetRace(rock, 3);\n"
      "vPlanetRace2 = PlanetRace(rock);\n"
      "vStarOwner = StarOwner(star);\n"
      "StarOwner(star, 2);\n"
      "vStarOwner2 = StarOwner(star);\n"
      "vNilStarOwner = StarOwner(0);\n"
      "vNoKling = NoComeKlingToStar(star);\n"
      "NoComeKlingToStar(star, 1);\n"
      "vNoKling2 = NoComeKlingToStar(star);\n"
      "vNilKling = NoComeKlingToStar(0);\n"
      "vPlanets = StarPlanets(star);\n"
      "vPlanetAt = StarPlanets(star, 0);\n"
      "vPlanetOut = StarPlanets(star, 5);\n"
      "vNilPlanets = StarPlanets(0);\n"
      "vTech = GalaxyTechLevel();\n"
      "vGov = GotoGov();\n"
      "GotoGov(9);\n"
      "vGov2 = GotoGov();\n",
      state);
  declare(program, {"vG0", "vG1", "vG2", "vBad1", "vBad4", "vBadCleared",
                    "vNilBad", "vSpeed", "vOwner", "vOwner2", "vNilOwner",
                    "vGetOwner", "vClan0", "vClan1", "vClan2", "vPlanetOwner",
                    "vPlanetOwner2", "vPlanetRace", "vPlanetRace2", "vStarOwner",
                    "vStarOwner2", "vNilStarOwner", "vNoKling", "vNoKling2",
                    "vNilKling", "vPlanets", "vPlanetAt", "vPlanetOut",
                    "vNilPlanets", "vTech", "vGov", "vGov2", "home", "rock",
                    "star"});
  program.variables()["home"] = Value::from_dword(home);
  program.variables()["rock"] = Value::from_dword(rock);
  program.variables()["star"] = Value::from_dword(star);
  program.run();

  check_equal(program.variable("vG0").as_int(), 1,
              "GroupShip returns the first ship of a group");
  check_equal(program.variable("vG1").as_int(), 4,
              "GroupShip returns the second ship of a group");
  check_equal(program.variable("vG2").as_int(), 0,
              "GroupShip returns nil past the end of a group");
  check_equal(program.variable("vBad1").as_int(), 5,
              "GroupSetBad points every ship of the group at the enemy");
  check_equal(program.variable("vBad4").as_int(), 5,
              "GroupSetBad reaches the ship that joined the group");
  check_equal(program.variable("vBadCleared").as_int(), 0,
              "ShipSetBad clears the enemy with a zero handle");
  check_equal(program.variable("vNilBad").as_int(), 0,
              "ShipGetBad leaves a nil ship's result empty");
  check_equal(program.variable("vSpeed").as_int(), 42,
              "ShipSpeed reports the derived engine speed");
  check_equal(program.variable("vOwner").as_int(), 0,
              "ShipOwner reports oiMaloc for a ship nobody assigned a race to");
  check_equal(program.variable("vOwner2").as_int(), 7,
              "ShipOwner writes the new owner");
  check_equal(program.variable("vNilOwner").as_int(), -1,
              "ShipOwner answers -1 for a nil ship");
  check_equal(program.variable("vGetOwner").as_int(), 7,
              "GetOwner reads the same owner without the clan bookkeeping");
  check_equal(program.variable("vClan0").as_int(), 0,
              "ShipOwner reports the owner of a pirate before it joins a clan");
  check_equal(program.variable("vClan1").as_int(), 7,
              "ShipOwner reports the owner a pirate clan took");
  check_equal(program.variable("vClan2").as_int(), 0,
              "ShipOwner writes the owner back");
  check_equal(program.variable("vPlanetOwner").as_int(), 1,
              "PlanetOwner reports the planet owner");
  check_equal(program.variable("vPlanetOwner2").as_int(), 7,
              "PlanetOwner writes the new owner");
  check(!state.PlanetFor(home)->coalition_owned,
      "PlanetOwner clears the coalition flag for a pirate planet");
  check_equal(program.variable("vPlanetRace").as_int(), 0,
              "PlanetRace reports the unset race");
  check_equal(program.variable("vPlanetRace2").as_int(), 3,
              "PlanetRace writes the new race");
  check_equal(program.variable("vStarOwner").as_int(), 0,
              "StarOwner reports the coalition by default");
  check_equal(program.variable("vStarOwner2").as_int(), 2,
              "StarOwner writes the controlling faction");
  check_equal(program.variable("vNilStarOwner").as_int(), 0,
              "StarOwner answers 0 for a nil star");
  check_equal(program.variable("vNoKling").as_int(), 0,
              "NoComeKlingToStar is false by default");
  check_equal(program.variable("vNoKling2").as_int(), 1,
              "NoComeKlingToStar writes the flag");
  check_equal(program.variable("vNilKling").as_int(), 0,
              "NoComeKlingToStar leaves a nil star's result empty");
  check_equal(program.variable("vPlanets").as_int(), 1,
              "StarPlanets counts only the orbiting planets");
  check_equal(program.variable("vPlanetAt").as_int(), static_cast<int>(home),
              "StarPlanets(index) returns the planet handle");
  check_equal(program.variable("vPlanetOut").as_int(), 0,
              "StarPlanets returns nil past the end");
  check_equal(program.variable("vNilPlanets").as_int(), 0,
              "StarPlanets leaves a nil star's result empty");
  check_equal(program.variable("vTech").as_int(), 7,
              "GalaxyTechLevel reports the galaxy technology level");
  check_equal(program.variable("vGov").as_int(), 2,
              "GotoGov reports the pending docking dialogue");
  check_equal(program.variable("vGov2").as_int(), 9,
              "GotoGov writes the pending docking dialogue");
  // Galaxy.PirateClanCount and Galaxy.PirateCount only move for a ship of type
  // stPirate crossing between oiPirate and another owner, and they move in
  // opposite directions, so a round trip leaves both where they started.
  ScriptFunState clan;
  clan.AddShip(u"Flat");
  clan.AddShip(u"Pirate");
  clan.ships[1].type_id = 3;  // stPirate
  Program joins = make_program("ShipOwner(2, 7);\nShipOwner(1, 7);\n", clan);
  declare(joins, {});
  joins.run();
  check_equal(clan.pirate_clan_count, 1,
              "a pirate ship joining oiPirate raises the clan count");
  check_equal(clan.pirate_count, -1,
              "the pirate count drops by one");
  check_equal(clan.ships[0].owner, 7,
              "a ship of another type still takes the owner it was given");
  Program leaves = make_program("ShipOwner(2, 0);\n", clan);
  declare(leaves, {});
  leaves.run();
  check_equal(clan.pirate_clan_count, 0,
              "leaving oiPirate returns the ship to the pirate count");
  check_equal(clan.pirate_count, 0,
              "the two counters return to where they started");

  // The coalition flag is a set membership test, not a bitwise and: oiMaloc
  // (0) owns a planet and oiDominator (5) and oiUninhabited (6) do not, which
  // an `and` gets backwards on all three.
  ScriptFunState coalition;
  const std::uint32_t maloc = coalition.AddPlanet(u"Maloc");
  const std::uint32_t dominator = coalition.AddPlanet(u"Dominator");
  const std::uint32_t uninhabited = coalition.AddPlanet(u"Void");
  check(!coalition.PlanetFor(maloc)->coalition_owned,
      "a freshly created planet is uninhabited and not coalition owned");
  Program flags = make_program(
      "PlanetOwner(maloc, 0);\n"
      "PlanetOwner(dominator, 5);\n"
      "PlanetOwner(uninhabited, 6);\n",
      coalition);
  declare(flags, {"maloc", "dominator", "uninhabited"});
  flags.variables()["maloc"] = Value::from_dword(maloc);
  flags.variables()["dominator"] = Value::from_dword(dominator);
  flags.variables()["uninhabited"] = Value::from_dword(uninhabited);
  flags.run();
  check(coalition.PlanetFor(maloc)->coalition_owned,
      "a planet of oiMaloc is coalition owned");
  check(!coalition.PlanetFor(dominator)->coalition_owned,
      "a planet of oiDominator is not coalition owned");
  check(!coalition.PlanetFor(uninhabited)->coalition_owned,
      "an uninhabited planet is not coalition owned");
}

void test_galaxy_accessor_errors() {
  ScriptFunState state;
  make_state(state);

  const struct {
    const char* source;
    const char* description;
  } cases[] = {
      {"v = GroupShip(0);", "GroupShip raises without an index"},
      {"v = GroupSetBad(0);", "GroupSetBad raises without an enemy"},
      {"v = GroupSetBad(0, 1, 2);", "GroupSetBad raises on a third argument"},
      {"v = ShipSetBad(1);", "ShipSetBad raises without an enemy"},
      {"v = ShipSpeed();", "ShipSpeed raises without a ship"},
      {"v = ShipSpeed(1, 2);", "ShipSpeed raises on a second argument"},
      {"v = GetOwner();", "GetOwner raises without a ship"},
      {"v = GetOwner(0);", "GetOwner raises on a nil ship"},
  };
  for (const auto& test : cases) {
    Program program = make_program(test.source, state);
    declare(program, {"v"});
    check(throws_script_error(program), test.description);
  }

  // GotoGov checks no argument at all: it answers the field it reads and then
  // writes the first argument, so a bare call leaves the field alone.
  Program bare = make_program("v = GotoGov();", state);
  declare(bare, {"v"});
  bare.run();
  check_equal(bare.variable("v").as_int(), 0,
              "GotoGov answers with no argument at all");
  check_equal(state.pending_dock_dialogue, 0,
              "GotoGov without an argument writes nothing");

  state.pending_dock_dialogue = 5;
  Program extra = make_program("v = GotoGov(3, 4);", state);
  declare(extra, {"v"});
  extra.run();
  check_equal(extra.variable("v").as_int(), 5,
              "GotoGov reads before it writes");
  check_equal(state.pending_dock_dialogue, 3,
              "GotoGov keeps the first argument and ignores the rest");

  // SF_GalaxyTechLevel checks nothing at all, so an extra argument is ignored.
  state.galaxy_tech_level = 4;
  Program tolerant = make_program("v = GalaxyTechLevel(1);", state);
  declare(tolerant, {"v"});
  tolerant.run();
  check_equal(tolerant.variable("v").as_int(), 4,
              "GalaxyTechLevel reads the field and ignores any argument");
}

void test_galaxy_builtins_errors() {
  ScriptFunState state;
  make_state(state);

  Program wrong_arity = make_program("v = HaveProgramm(1, 2);", state);
  declare(wrong_arity, {"v"});
  check(throws_script_error(wrong_arity), "HaveProgramm raises on a bad arity");

  ScriptFunState bare;
  bare.AddShip(u"LoneShip");
  Program no_player = make_program("v = HaveProgramm(0);", bare);
  declare(no_player, {"v"});
  check(throws_script_error(no_player), "HaveProgramm raises without a player");

  Program bad_destroy = make_program("v = ShipDestroyType(1, 2);", state);
  declare(bad_destroy, {"v"});
  check(throws_script_error(bad_destroy),
        "ShipDestroyType raises on a bad arity");

  Program bad_planet = make_program("v = PlanetToStar(1, 2);", state);
  declare(bad_planet, {"v"});
  check(throws_script_error(bad_planet), "PlanetToStar raises on a bad arity");

  Program bad_random = make_program("v = Rnd(5);", state);
  declare(bad_random, {"v"});
  check(throws_script_error(bad_random), "Rnd raises on a bad arity");
}

void test_object_model_builtins() {
  ScriptFunState state;
  const std::uint32_t ship = state.AddShip(u"Wing");
  const std::uint32_t planet = state.AddPlanet(u"Terra");
  const std::uint32_t star = state.AddStar(u"Altair", 10, 20);
  check_equal(ship, 1, "the first ship gets handle 1");
  check_equal(planet, 2, "a planet handle continues the handle space");
  check_equal(star, 3, "a star handle continues the handle space");
  check_equal(state.objects.size(), 3, "every object gets a record");
  check(state.objects[0].kind == ScriptObjectKind::kShip,
        "the object record keeps the ship kind");
  check(state.objects[1].kind == ScriptObjectKind::kPlanet,
        "the object record keeps the planet kind");
  check_equal(state.ShipFor(ship)->id, 1, "Id stays kind-local");
  check_equal(state.PlanetFor(planet)->id, 1,
              "the planet id is kind-local, its handle is not");
  check(state.ShipFor(planet) == nullptr,
        "ShipFor refuses a planet handle");
  check(state.PlanetFor(ship) == nullptr, "PlanetFor refuses a ship handle");

  state.ShipFor(ship)->type_name = u"Ranger";

  Program names = make_program(
      "a = Name(1);\n"
      "b = ShortName(1);\n"
      "c = Name(2);\n"
      "d = ShortName(2);\n"
      "e = Name(3);\n"
      "f = Name(0);\n"
      "g = ShortName(9);\n"
      "h = Id(1);\n"
      "i = Id(0);\n"
      "j = Id(2);\n",
      state);
  declare(names, {"a", "b", "c", "d", "e", "f", "g", "h", "i", "j"});
  names.run();
  check_text(names.variable("a").as_string(), "Ranger Wing",
             "Name prefixes the ship type name");
  check_text(names.variable("b").as_string(), "Wing",
             "ShortName is the bare ship name");
  check_text(names.variable("c").as_string(), "Terra",
             "Name reads the planet name");
  check_text(names.variable("d").as_string(), "Terra",
             "ShortName falls back to the name for a planet");
  check_text(names.variable("e").as_string(), "Altair",
             "Name reads the star name");
  check_text(names.variable("f").as_string(), "NameError",
             "Name answers NameError for a nil object");
  check_text(names.variable("g").as_string(), "NameError",
             "ShortName answers NameError for an unknown handle");
  check_equal(names.variable("h").as_int(), 1, "Id returns the kind-local id");
  check_equal(names.variable("i").as_int(), 0,
              "Id answers 0 for a nil object instead of raising");
  check_equal(names.variable("j").as_int(), 1,
              "Id reads the planet's kind-local id");

  Program renamed = make_program(
      "SetName(2, 'NewTerra');\n"
      "v = Name(2);\n"
      "w = ShortName(2);\n",
      state);
  declare(renamed, {"v", "w"});
  renamed.run();
  check_text(renamed.variable("v").as_string(), "NewTerra",
             "SetName renames the planet");
  check_text(renamed.variable("w").as_string(), "NewTerra",
             "SetName clears the short name override");
  check(state.PlanetFor(planet)->name == std::u16string(u"NewTerra"),
        "SetName writes the planet record too");

  ScriptFunState bare;
  bare.AddShip(u"Lone");
  Program bad_name = make_program("v = Name(0);", bare);
  declare(bad_name, {"v"});
  bad_name.run();
  check_text(bad_name.variable("v").as_string(), "NameError",
             "Name answers NameError without any object");

  Program nil_set = make_program("SetName(9, 'X');", state);
  declare(nil_set, {});
  check(throws_script_error(nil_set), "SetName raises on an unknown handle");

  Program dialogs = make_program(
      "x = Dialog(7, 2, 3);\n"
      "y = Dialog(0);\n"
      "z = Dialog(8, 99);\n"
      "k = Dialog(4);\n",
      state);
  declare(dialogs, {"x", "y", "z", "k"});
  dialogs.run();
  check_equal(dialogs.variable("x").as_int(), 1,
              "Dialog accepts resolvable object handles");
  check_equal(dialogs.variable("y").as_int(), 0,
              "Dialog(0) is the no-op of the original");
  check_equal(dialogs.variable("z").as_int(), 0,
              "Dialog rejects an unknown object");
  check_equal(dialogs.variable("k").as_int(), 0,
              "Dialog(id) without objects has no ship to talk to");
  check_equal(state.current_dialog, 7,
              "Dialog records the last accepted id");
  check_equal(state.CallCount("Dialog"), 4, "Dialog records every call");

  const std::uint32_t place = state.AddPlace(u"PlaceEA", 3, 100);
  check_equal(place, 1, "places are indexed from one");
  Program items = make_program(
      std::string("v = UselessItemCreate('Asteroid', 1, ") +
      std::to_string(place) + ");\nn = Name(v);\nm = ShortName(v);\n",
      state);
  declare(items, {"v", "n", "m"});
  items.run();
  check_equal(items.variable("v").as_int(), 4,
              "UselessItemCreate returns the item handle");
  check(state.objects[3].kind == ScriptObjectKind::kItem,
        "the created item joins the object space");
  check_text(items.variable("n").as_string(), "Asteroid",
             "Name reads the created item");
  check_text(items.variable("m").as_string(), "Asteroid",
             "ShortName falls back to the item name");
  check_equal(state.ItemFor(items.variable("v").as_dword())->place,
              static_cast<int>(place),
              "the item records its place");
  check_equal(state.ItemFor(items.variable("v").as_dword())->script_item, 1,
              "the item records its script item");

  Program bad_place = make_program("v = UselessItemCreate('X', 1, 9);", state);
  declare(bad_place, {"v"});
  check(throws_script_error(bad_place),
        "UselessItemCreate raises on an unknown place");
}

void test_item_builtins() {
  ScriptFunState state;
  Program program = make_program(
      "food = CreateGoods(1, 3);\n"
      "arms = CreateGoods(6, 5);\n"
      "wild = CreateGoods(9, 5);\n"
      "hull = CreateHull(2, 250, 3, 2);\n"
      "pirate = CreateHull(1, 100, 1, 7, 1, 1);\n"
      "weapon = CreateEquipment(53, 20, 10, 2);\n"
      "cistern = CreateEquipment(72, 10, 4, 2);\n"
      "tanks = CreateEquipment(43, 15, 5, 2);\n"
      "custom = CreateCustomWeapon('IonCannon', 20, 9, 2);\n"
      "relic = CreateCustomArt('Relic', 15, 500, 3);\n"
      "art = CreateArt(10, 2);\n"
      "mm = CreateMM(3);\n"
      "nodes = CreateNodes(10, 1);\n"
      "rock = CreateCustomCountableItem('Rock', 7);\n"
      "zond = CreateZond(4, 4, 3, 3, 3);\n"
      "quest = CreateQuestItem('Usl_AncientCrystal');\n",
      state);
  declare(program, {"food", "arms", "wild", "hull", "pirate", "weapon",
                    "cistern", "tanks", "custom", "relic", "art", "mm",
                    "nodes", "rock", "zond", "quest"});
  program.run();

  const std::uint32_t food = program.variable("food").as_dword();
  const std::uint32_t arms = program.variable("arms").as_dword();
  const std::uint32_t wild = program.variable("wild").as_dword();
  const std::uint32_t hull = program.variable("hull").as_dword();
  const std::uint32_t pirate = program.variable("pirate").as_dword();
  const std::uint32_t weapon = program.variable("weapon").as_dword();
  const std::uint32_t cistern = program.variable("cistern").as_dword();
  const std::uint32_t tanks = program.variable("tanks").as_dword();
  const std::uint32_t custom = program.variable("custom").as_dword();
  const std::uint32_t relic = program.variable("relic").as_dword();
  const std::uint32_t art = program.variable("art").as_dword();
  const std::uint32_t mm = program.variable("mm").as_dword();
  const std::uint32_t nodes = program.variable("nodes").as_dword();
  const std::uint32_t rock = program.variable("rock").as_dword();
  const std::uint32_t zond = program.variable("zond").as_dword();
  const std::uint32_t quest = program.variable("quest").as_dword();

  check_equal(state.item_objects.size(), 16,
              "every creator appends exactly one record");
  check(food == 1 && arms == 2 && wild == 3 && hull == 4 && pirate == 5 &&
            weapon == 6 && cistern == 7 && tanks == 8 && custom == 9 &&
            relic == 10 && art == 11 && mm == 12 && nodes == 13 &&
            rock == 14 && zond == 15 && quest == 16,
        "the creators hand back the handles in call order");

  // SF_CreateGoods: Quantity and Weight both take the stack count, and Cost is
  // priced through GoodsMarket[Kind].AveragePrice.
  const ScriptItemObject& goods = *state.ItemObjectFor(arms);
  check(goods.cls == ScriptItemClass::kGoods, "CreateGoods builds TGoods");
  check_equal(goods.item_type, 6, "the goods kind stays the TItemType");
  check_equal(goods.quantity, 5, "CreateGoods records the quantity");
  check_equal(goods.weight, 5, "TGoods.Init sets Weight := Quantity");
  check_equal(goods.cost, 500, "the stack is priced at the market average");
  check_equal(state.ItemObjectFor(food)->cost, 120,
              "every goods kind prices itself from its own market row");
  check_equal(state.ItemObjectFor(wild)->cost, 0,
              "a kind without a market row costs nothing");

  // SF_CreateHull: THull.Init ties HullPoints to Weight and leaves Cost and
  // Armor to the hull series tables the port has no copy of.
  const ScriptItemObject& shell = *state.ItemObjectFor(hull);
  check(shell.cls == ScriptItemClass::kHull, "CreateHull builds THull");
  check_equal(shell.item_type, 42, "a hull keeps the t_Hull type");
  check_equal(shell.weight, 250, "the hull capacity is its weight");
  check_equal(shell.hull_points, 250, "HullPoints follows the capacity");
  check_equal(shell.hull_type, 2, "the hull type is stored verbatim");
  check_equal(shell.level, 3, "the hull level is stored verbatim");
  check_equal(shell.owner, 2, "the hull owner is stored verbatim");
  check(shell.hull_series == -1, "an unlisted hull has no series");
  check_equal(shell.cost, 0, "the hull cost needs the series table");
  const ScriptItemObject& raider = *state.ItemObjectFor(pirate);
  check_equal(raider.hull_series, 1, "CreateHull stores the series argument");
  check(raider.pirate_built, "the pirate flag of CreateHull is stored");
  check_equal(raider.owner, 7, "a pirate hull records its owner");

  // SF_CreateEquipment: CreateGeneratedEquipment clamps the level to 1..8 and
  // builds t_Hull..t_CustomWeapon; a custom weapon never reaches its Init.
  check_equal(state.ItemObjectFor(weapon)->level, 8,
              "CreateEquipment clamps the level to 8");
  check(state.ItemObjectFor(weapon)->cls == ScriptItemClass::kWeapon,
        "t_Weapon4 builds TWeapon");
  check_equal(state.ItemObjectFor(cistern)->cost, 100,
              "TCistern.Init prices a cistern at ten per unit");
  check(state.ItemObjectFor(cistern)->cls == ScriptItemClass::kCistern,
        "t_Cistern takes its own branch");
  check_equal(state.ItemObjectFor(cistern)->level, 4,
              "a cistern level is not clamped");
  check(state.ItemObjectFor(tanks)->cls == ScriptItemClass::kEquipment,
        "t_FuelTanks builds plain TEquipment");
  check_equal(state.ItemObjectFor(tanks)->weight, 15,
              "the equipment weight is stored verbatim");

  Program nil_equipment = make_program(
      "a = CreateEquipment(68, 20, 5, 2);\n"
      "b = CreateEquipment(0, 1, 1, 1);\n"
      "c = CreateEquipment(69, 1, 1, 1);\n"
      "d = CreateArt(0, 1);\n",
      state);
  declare(nil_equipment, {"a", "b", "c", "d"});
  nil_equipment.run();
  check_equal(nil_equipment.variable("a").as_dword(), 17,
              "CreateEquipment returns the custom weapon it allocated");
  check(state.ItemObjectFor(17)->cls == ScriptItemClass::kCustomWeapon,
        "t_CustomWeapon builds TCustomWeapon");
  check_equal(state.ItemObjectFor(17)->weight, 0,
              "a custom weapon from CreateEquipment skips its Init");
  check_equal(nil_equipment.variable("b").as_dword(), 0,
              "CreateEquipment refuses a goods kind");
  check_equal(nil_equipment.variable("c").as_dword(), 0,
              "CreateEquipment refuses a kind above t_CustomWeapon");
  check_equal(nil_equipment.variable("d").as_dword(), 0,
              "CreateArt refuses a kind outside the artefact range");

  // The custom and artefact creators keep the config name and the passed
  // weight/cost; the artefact weight comes from GetAverageItemSize.
  const ScriptItemObject& cannon = *state.ItemObjectFor(custom);
  check(cannon.cls == ScriptItemClass::kCustomWeapon,
        "CreateCustomWeapon builds TCustomWeapon");
  check_equal(cannon.item_type, 68, "a custom weapon keeps t_CustomWeapon");
  check_equal(state.ItemObjectFor(custom)->level, 9,
             "CreateCustomWeapon does not clamp the level");
  check_text(ToUtf8(cannon.config_name), "IonCannon",
             "the custom weapon keeps its config name");
  check_equal(state.ItemObjectFor(relic)->weight, 15,
              "CreateCustomArt stores the weight");
  check_equal(state.ItemObjectFor(relic)->cost, 500,
              "CreateCustomArt stores the cost");
  check(state.ItemObjectFor(relic)->cls == ScriptItemClass::kArtefactCustom,
        "t_Artefact builds TArtefactCustom");
  check_equal(state.ItemObjectFor(art)->weight, 12,
              "CreateArt weighs the artefact at its average size");
  check_equal(state.ItemObjectFor(art)->cost, 0,
              "the artefact cost needs the per-type scales");
  check_equal(state.ItemObjectFor(art)->owner, 2,
              "CreateArt stores the owner");

  // SF_CreateMM stores the template index one-based and weighs the module at
  // one; SF_CreateNodes/SF_CreateCustomCountableItem are broken stacks.
  check_equal(state.ItemObjectFor(mm)->micro_module_index, 4,
             "CreateMM stores the zero-based index one-based");
  check_equal(state.ItemObjectFor(mm)->weight, 1,
             "a micro module weighs one");
  check_equal(state.ItemObjectFor(mm)->owner, 6,
             "a micro module is owned by the uninhabited race");
  check_equal(state.ItemObjectFor(nodes)->quantity, 10,
             "CreateNodes records the stack count");
  check_equal(state.ItemObjectFor(nodes)->cost, 100,
             "CreateNodes prices a node at ten");
  check_equal(state.ItemObjectFor(nodes)->owner, 5,
             "CreateNodes is owned by the Dominators");
  check_equal(state.ItemObjectFor(nodes)->subrace, 1,
             "CreateNodes stores the series argument");
  check(state.ItemObjectFor(nodes)->broken,
        "a countable stack starts broken");
  check_equal(state.ItemObjectFor(rock)->cost, 7,
             "a countable item costs its stack count");
  check_equal(state.ItemObjectFor(rock)->owner, 6,
              "a custom countable item is uninhabited");

  // SF_CreateZond: TSatellite.InitGenerated rolls the exploration rates, and
  // the port keeps what the call sites pass.
  check(state.ItemObjectFor(zond)->cls == ScriptItemClass::kSatellite,
        "CreateZond builds TSatellite");
  check_equal(state.ItemObjectFor(zond)->owner, 4,
              "CreateZond stores the owner");
  check_equal(state.ItemObjectFor(zond)->satellite_type, 4,
              "the satellite kind is TSatellite.SatelliteTypeId");
  check_equal(state.ItemObjectFor(zond)->subrace, 0,
              "a satellite carries no DominatorSeries");
  check_equal(state.ItemObjectFor(zond)->land_exploration, 3,
              "CreateZond stores the exploration rates");

  // SF_CreateQuestItem: TUselessItem reads its weight and cost from a config
  // block the port has no copy of, and a negative owner leaves the default.
  check(state.ItemObjectFor(quest)->cls == ScriptItemClass::kUselessItem,
        "CreateQuestItem builds TUselessItem");
  check_equal(state.ItemObjectFor(quest)->item_type, 70,
              "a quest item keeps t_UselessItem");
  check_equal(state.ItemObjectFor(quest)->owner, 6,
              "a quest item defaults to the uninhabited owner");
  check_text(ToUtf8(state.ItemObjectFor(quest)->config_name),
             "Usl_AncientCrystal", "CreateQuestItem keeps the config name");
  check_equal(state.ItemObjectFor(quest)->weight, 0,
              "the quest item weight needs the config block");

  Program quest_owner = make_program(
      "a = CreateQuestItem('Rock', 2);\n"
      "b = CreateQuestItem('Rock', -1);\n",
      state);
  declare(quest_owner, {"a", "b"});
  quest_owner.run();
  check_equal(state.ItemObjectFor(quest_owner.variable("a").as_dword())->owner,
              2, "CreateQuestItem takes an explicit owner");
  check_equal(state.ItemObjectFor(quest_owner.variable("b").as_dword())->owner,
              6, "a negative owner leaves the default");

  // The third argument of CreateGoods is TGoods.NaturalFlag.
  Program natural = make_program(
      "a = CreateGoods(1, 3, 1);\nb = CreateGoods(1, 3);\n", state);
  declare(natural, {"a", "b"});
  natural.run();
  check(state.ItemObjectFor(natural.variable("a").as_dword())->natural,
        "CreateGoods stores the natural flag");
  check(!state.ItemObjectFor(natural.variable("b").as_dword())->natural,
        "a goods stack is natural only when asked for");

  // The readers resolve a physical handle and a TScriptItem handle alike.
  Program readers = make_program(
      "a = ItemType(2);\n"
      "b = ItemType(0);\n"
      "c = ItemCost(2);\n"
      "d = ItemOwner(4);\n"
      "e = ItemSize(2);\n"
      "f = ItemSize(2, 'Count');\n"
      "g = ItemSize(14, 'Count');\n"
      "h = ItemSubrace(13);\n"
      "i = ItemSubrace(2);\n"
      "j = ItemIsBroken(13);\n"
      "k = ItemIsBroken(2);\n"
      "l = ItemFullName(16);\n"
      "m = ItemFullName(2);\n"
      "n = ItemDestroy(2);\n",
      state);
  declare(readers, {"a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k",
                    "l", "m", "n"});
  readers.run();
  check_equal(readers.variable("a").as_int(), 6, "ItemType reads the type");
  check_equal(readers.variable("b").as_int(), 0,
              "ItemType answers 0 for a nil item");
  check_equal(readers.variable("c").as_int(), 500, "ItemCost reads the cost");
  check_equal(readers.variable("d").as_int(), 2, "ItemOwner reads the owner");
  check_equal(readers.variable("e").as_int(), 5, "ItemSize reads the weight");
  check_equal(readers.variable("f").as_int(), 5,
              "ItemSize(item, 'Count') reads the quantity of goods");
  check_equal(readers.variable("g").as_int(), 7,
              "ItemSize(item, 'Count') reads the stack of a countable item");
  check_equal(readers.variable("h").as_int(), 1,
              "ItemSubrace reads a countable item like an equipment");
  check_equal(readers.variable("i").as_int(), 0,
              "ItemSubrace reads nothing out of a goods item");
  check_equal(readers.variable("j").as_int(), 1,
              "ItemIsBroken reports a broken stack");
  check_equal(readers.variable("k").as_int(), 0,
              "ItemIsBroken reports an unbroken goods item");
  check_text(readers.variable("l").as_string(), "Usl_AncientCrystal",
             "ItemFullName answers the config name");
  check_text(readers.variable("m").as_string(), "",
             "ItemFullName is empty without a config name");
  check_equal(readers.variable("n").as_int(), 0,
              "ItemDestroy reads a fresh DestroyFlag");

  // The setters report the previous value and then write, like every SF_Item*
  // of the original.
  Program setters = make_program(
      "a = ItemCost(2, 700);\n"
      "b = ItemOwner(4, 7);\n"
      "c = ItemDestroy(2, 1);\n"
      "d = ItemSubrace(13, 2);\n",
      state);
  declare(setters, {"a", "b", "c", "d"});
  setters.run();
  check_equal(setters.variable("a").as_int(), 500,
              "ItemCost answers the old cost");
  check_equal(state.ItemObjectFor(arms)->cost, 700,
              "ItemCost writes the new cost");
  check_equal(setters.variable("b").as_int(), 2,
              "ItemOwner answers the old owner");
  check_equal(state.ItemObjectFor(hull)->owner, 7,
              "ItemOwner writes the new owner");
  check_equal(setters.variable("c").as_int(), 0,
              "ItemDestroy answers the old flag");
  check_equal(state.ItemObjectFor(arms)->destroy_flag, 1,
              "ItemDestroy writes the new flag");
  check_equal(state.ItemObjectFor(nodes)->subrace, 2,
              "ItemSubrace writes the new series");

  // ItemSize rescales Cost along with the stack, and the goods path rescales
  // twice, which is what the native comment about the countable-item offset
  // documents.
  Program resize = make_program(
      "ItemSize(2, 10);\n"
      "ItemSize(14, 5, 'Count');\n",
      state);
  declare(resize, {});
  resize.run();
  check_equal(state.ItemObjectFor(arms)->cost, 2800,
              "the goods rescale runs twice");
  check_equal(state.ItemObjectFor(arms)->quantity, 10,
              "the goods resize sets the quantity");
  check_equal(state.ItemObjectFor(arms)->weight, 10,
              "the goods resize sets the weight");
  check_equal(state.ItemObjectFor(rock)->cost, 5,
              "the countable rescale runs once");
  check_equal(state.ItemObjectFor(rock)->quantity, 5,
              "a counted resize sets the stack count");
  check_equal(state.ItemObjectFor(rock)->weight, 5,
              "the unit size is one, so the weight follows the count");

  // A TScriptItem handle unwraps to its physical item, the way
  // `if Obj is TScriptItem then Item := TScriptItem(Obj).Item` does.
  const std::uint32_t binding = state.AddItem(u"Asteroid");
  state.ItemFor(binding)->item = food;
  Program unwrapped = make_program(
      "a = ItemType(b);\nc = ItemCost(b);\n", state);
  declare(unwrapped, {"a", "b", "c"});
  unwrapped.variables()["b"] = Value::from_dword(binding);
  unwrapped.run();
  check_equal(unwrapped.variable("a").as_int(), 1,
              "a TScriptItem handle reads its item type");
  check_equal(unwrapped.variable("c").as_int(), 120,
              "a TScriptItem handle reads its item cost");

  // SF_FreeItem marks the record freed: every reader then answers as for nil,
  // while the record itself stays so the handle keeps resolving.
  Program freed = make_program(
      "FreeItem(2);\n"
      "a = ItemType(2);\n"
      "c = ItemCost(2);\n"
      "e = ItemSize(2);\n"
      "l = ItemFullName(2);\n"
      "n = ItemDestroy(2);\n"
      "FreeItem(2);\n"
      "FreeItem(0);\n",
      state);
  declare(freed, {"a", "c", "e", "l", "n"});
  freed.run();
  check_equal(freed.variable("a").as_int(), 0,
              "a freed item reads as nil for ItemType");
  check_equal(freed.variable("c").as_int(), 0,
              "a freed item reads as nil for ItemCost");
  check_equal(freed.variable("e").as_int(), 0,
              "a freed item reads as nil for ItemSize");
  check_text(freed.variable("l").as_string(), "",
             "a freed item reads as nil for ItemFullName");
  check_equal(freed.variable("n").as_int(), 0,
              "a freed item reads as nil for ItemDestroy");
  check(state.ItemObjectFor(arms)->freed, "FreeItem marks the record");
  check_equal(state.item_objects.size(), 21,
              "FreeItem keeps the records");
  check_equal(state.ItemFor(binding)->item, food,
              "FreeItem(physical) does not touch an unrelated binding");

  Program bad_arity = make_program("CreateGoods(1);", state);
  declare(bad_arity, {});
  check(throws_script_error(bad_arity),
        "CreateGoods raises without a quantity");
  Program bad_arity_two = make_program("CreateQuestItem();", state);
  declare(bad_arity_two, {});
  check(throws_script_error(bad_arity_two),
        "CreateQuestItem raises without a name");
  Program bad_arity_three = make_program("ItemType();", state);
  declare(bad_arity_three, {});
  check(throws_script_error(bad_arity_three), "ItemType raises without an item");
  check_equal(state.CallCount("CreateGoods"), 5, "CreateGoods records calls");
  check_equal(state.CallCount("ItemType"), 4, "ItemType records calls");
}

void test_ship_containers() {
  ScriptFunState state;
  const std::uint32_t player = make_state(state);
  const std::uint32_t star = state.AddStar(u"Sol");
  const std::uint32_t binding = state.AddItem(u"Crystal");
  const std::uint32_t blank = state.AddItem(std::u16string{});
  Program program = make_program(
      "cargo1 = CreateGoods(0, 5);\n"
      "cargo2 = CreateGoods(0, 3);\n"
      "rock1 = CreateCustomCountableItem('Rock', 7);\n"
      "hull = CreateHull(2, 250, 3, 2);\n"
      "hull2 = CreateHull(1, 100, 1, 1);\n"
      "weapon = CreateEquipment(53, 20, 10, 2);\n"
      "relic = CreateCustomArt('Relic', 15, 500, 3);\n"
      "AddItemToShip(ship, cargo1);\n"
      "AddItemToShip(ship, cargo2);\n"
      "AddItemToShip(ship, rock1);\n"
      "AddItemToShip(ship, hull);\n"
      "AddItemToShip(ship, weapon);\n"
      "AddItemToShip(ship, relic);\n"
      "AddItemToShip(other_ship, hull2);\n",
      state);
  declare(program,
          {"cargo1", "cargo2", "rock1", "hull", "hull2", "weapon", "relic",
           "ship", "other_ship"});
  program.variables()["ship"] = Value::from_dword(player);
  program.variables()["other_ship"] = Value::from_dword(1);
  program.run();

  // SF_AddItemToShip sends goods to the cargo slot and frees them, a countable
  // item to the inventory, a hull to slot 0 and the equipped hull slot, an
  // artefact to Artefacts and any other equipment to the inventory.
  const std::uint32_t cargo1 = program.variable("cargo1").as_dword();
  const std::uint32_t cargo2 = program.variable("cargo2").as_dword();
  const std::uint32_t rock1 = program.variable("rock1").as_dword();
  const std::uint32_t hull = program.variable("hull").as_dword();
  const std::uint32_t hull2 = program.variable("hull2").as_dword();
  const std::uint32_t weapon = program.variable("weapon").as_dword();
  const std::uint32_t relic = program.variable("relic").as_dword();
  ShipInfo* ship = state.FindShip(player);
  check(ship != nullptr, "the test state resolves the player ship");
  check(state.ItemObjectFor(cargo1)->freed, "the first food stack is freed");
  check(state.ItemObjectFor(cargo2)->freed,
        "the second food stack merges and is freed");
  check_equal(ship->cargo_goods[0].count, 8,
              "two food stacks merge into one cargo slot");
  check_equal(ship->cargo_goods[0].total_cost, 240,
              "the merged cargo keeps both prices");
  check(!state.ItemObjectFor(rock1)->freed, "a countable item stays alive");
  check_equal(ship->equipped_hull, hull, "the hull equips into slot 0");
  check_equal(ship->inventory.size(), 3,
              "the hull, the stack and the weapon land in the inventory");
  check_equal(ship->inventory[0], hull, "the hull takes slot 0");
  check_equal(ship->inventory[1], rock1, "the stack follows the hull");
  check_equal(ship->inventory[2], weapon, "the weapon joins the inventory");
  check_equal(ship->artefacts.size(), 1, "the artefact goes to Artefacts");
  check_equal(ship->artefacts[0], relic, "Artefacts keeps the handle");
  check_equal(state.FindShip(1)->equipped_hull, hull2,
              "the second hull equips on its own ship");

  // Group 20 sits past the last object handle, so ItemIn reads it as a group
  // index and not as an object; a group index that collides with a handle is
  // ambiguous and the port resolves the object first.
  state.SetGroupShip(20, player);
  Program readers = make_program(
      "a = ShipItems(ship);\n"
      "b = ShipItems(ship, 0);\n"
      "c = ShipItems(ship, 1);\n"
      "d = ShipItems(ship, 3);\n"
      "e = ShipItems(ship, 5);\n"
      "f = ShipItems(0);\n"
      "g = ShipArts(ship);\n"
      "h = ShipArts(ship, 0);\n"
      "i = ShipArts(ship, 1);\n"
      "j = FindItemInShip(ship, rock1);\n"
      "k = FindItemInShip(ship, relic);\n"
      "l = FindItemInShip(ship, cargo1);\n"
      "m = FindItemInShip(ship, weapon);\n"
      "n = ItemIn(rock1, ship);\n"
      "o = ItemIn(rock1, star);\n"
      "p = ItemIn(cargo1, ship);\n"
      "q = ItemIn(rock1, 20);\n"
      "r = ItemIn(hull, 20);\n"
      "s = ShipItems(other_ship);\n",
      state);
  declare(readers, {"a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k", "l",
                    "m", "n", "o", "p", "q", "r", "s", "ship", "other_ship",
                    "star", "rock1", "cargo1", "relic", "weapon", "hull"});
  readers.variables()["ship"] = Value::from_dword(player);
  readers.variables()["other_ship"] = Value::from_dword(1);
  readers.variables()["star"] = Value::from_dword(star);
  readers.variables()["rock1"] = Value::from_dword(rock1);
  readers.variables()["cargo1"] = Value::from_dword(cargo1);
  readers.variables()["relic"] = Value::from_dword(relic);
  readers.variables()["weapon"] = Value::from_dword(weapon);
  readers.variables()["hull"] = Value::from_dword(hull);
  readers.run();

  check_equal(readers.variable("a").as_int(), 3, "ShipItems counts the hold");
  check_equal(readers.variable("b").as_dword(), hull,
              "the hull sits at inventory slot 0");
  check_equal(readers.variable("c").as_dword(), rock1,
              "the stack sits behind the hull");
  check_equal(readers.variable("d").as_dword(), 0,
              "ShipItems answers 0 past the end of the hold");
  check_equal(readers.variable("e").as_dword(), 0,
              "ShipItems answers 0 for a far index");
  check_equal(readers.variable("f").as_int(), 0,
              "ShipItems answers 0 for a nil ship");
  check_equal(readers.variable("g").as_int(), 1, "ShipArts counts the artefacts");
  check_equal(readers.variable("h").as_dword(), relic,
              "ShipArts reads the first artefact");
  check_equal(readers.variable("i").as_dword(), 0,
              "ShipArts answers 0 past the end of the list");
  check_equal(readers.variable("j").as_int(), 1,
              "FindItemInShip finds the stack in the inventory");
  check_equal(readers.variable("k").as_int(), 0,
              "FindItemInShip falls back to the artefacts");
  check_equal(readers.variable("l").as_int(), -1,
              "a freed cargo item is in no list");
  check_equal(readers.variable("m").as_int(), 2,
              "FindItemInShip reads the weapon position");
  check_equal(readers.variable("n").as_int(), 1, "ItemIn reports the ship");
  check_equal(readers.variable("o").as_int(), 0,
              "a star holds no items in the port");
  check_equal(readers.variable("p").as_int(), 0,
              "a freed item is in no ship");
  check_equal(readers.variable("q").as_int(), 1,
              "the group lookup reads the bound ship");
  check_equal(readers.variable("r").as_int(), 0,
              "the group lookup skips inventory slot 0");
  check_equal(readers.variable("s").as_int(), 1,
              "every ship keeps its own hold");

  Program removals = make_program(
      "a = GetItemFromShip(ship, 0);\n"
      "b = ShipItems(ship);\n"
      "c = GetItemFromShip(ship, rock1);\n"
      "d = ShipItems(ship);\n"
      "e = GetItemFromShip(ship, 9);\n"
      "f = GetItemFromShip(other_ship, 0);\n"
      "g = ShipItems(other_ship);\n"
      "h = GetArtFromShip(ship, relic);\n"
      "i = ShipArts(ship);\n"
      "j = GetArtFromShip(ship, 3);\n",
      state);
  declare(removals,
          {"a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "ship",
           "other_ship", "rock1", "relic"});
  removals.variables()["ship"] = Value::from_dword(player);
  removals.variables()["other_ship"] = Value::from_dword(1);
  removals.variables()["rock1"] = Value::from_dword(rock1);
  removals.variables()["relic"] = Value::from_dword(relic);
  removals.run();

  check_equal(removals.variable("a").as_dword(), hull,
              "GetItemFromShip hands back the hull");
  check_equal(state.FindShip(player)->equipped_hull, 0,
              "removing the hull unequips it");
  check_equal(removals.variable("b").as_int(), 2,
              "the hull leaves the hold");
  check_equal(removals.variable("c").as_dword(), rock1,
              "GetItemFromShip removes an item by handle");
  check_equal(removals.variable("d").as_int(), 1,
              "the stack leaves the hold");
  check_equal(removals.variable("e").as_dword(), 0,
              "GetItemFromShip answers 0 for an index past the end");
  check_equal(removals.variable("f").as_dword(), hull2,
              "GetItemFromShip removes the second hull");
  check_equal(state.FindShip(1)->equipped_hull, 0,
              "the second ship loses its hull too");
  check_equal(removals.variable("g").as_int(), 0, "the other hold is empty");
  check_equal(removals.variable("h").as_dword(), relic,
              "GetArtFromShip removes an artefact by handle");
  check_equal(removals.variable("i").as_int(), 0,
              "the artefacts list is empty");
  check_equal(removals.variable("j").as_dword(), 0,
              "GetArtFromShip answers 0 past the end");

  // A stack never merges with a differently named one, and the merge itself is
  // the TCountableItem.Merge rule: the counts add up and the cost follows.
  ScriptFunState merges;
  const std::uint32_t merge_player = make_state(merges);
  Program merge = make_program(
      "other = CreateCustomCountableItem('Ore', 1);\n"
      "first = CreateCustomCountableItem('Rock', 4);\n"
      "second = CreateCustomCountableItem('Rock', 2);\n"
      "AddItemToShip(ship, other);\n"
      "AddItemToShip(ship, first);\n"
      "AddItemToShip(ship, second);\n"
      "a = ShipItems(ship);\n"
      "b = ItemSize(first, 'Count');\n"
      "c = ItemSize(second, 'Count');\n",
      merges);
  declare(merge, {"other", "first", "second", "a", "b", "c", "ship"});
  merge.variables()["ship"] = Value::from_dword(merge_player);
  merge.run();
  const std::uint32_t first = merge.variable("first").as_dword();
  const std::uint32_t second = merge.variable("second").as_dword();
  check_equal(merge.variable("a").as_int(), 2,
              "a differently named stack stays on its own");
  check_equal(merge.variable("b").as_int(), 6,
              "the merge adds the stack counts");
  check_equal(merge.variable("c").as_int(), 0,
              "the absorbed stack reads as nil");
  check(merges.ItemObjectFor(second)->freed,
        "the absorbed stack is freed");
  check_equal(merges.ItemObjectFor(first)->weight, 6,
              "the merged stack weighs one per unit");
  check_equal(merges.ItemObjectFor(first)->cost, 6,
              "the merged stack costs one per unit");

  // The original scans the inventory from index 1, so a stack that already sits
  // at slot 0 never absorbs another one - the quirk the call sites live with.
  ScriptFunState quirk;
  const std::uint32_t quirk_player = make_state(quirk);
  quirk.SetGroupShip(20, quirk_player);
  Program stuck = make_program(
      "rock1 = CreateCustomCountableItem('Rock', 4);\n"
      "rock2 = CreateCustomCountableItem('Rock', 2);\n"
      "AddItemToShip(ship, rock1);\n"
      "AddItemToShip(ship, rock2);\n"
      "a = ShipItems(ship);\n"
      "b = ItemIn(rock1, 20);\n",
      quirk);
  declare(stuck, {"rock1", "rock2", "a", "b", "ship"});
  stuck.variables()["ship"] = Value::from_dword(quirk_player);
  stuck.run();
  check_equal(stuck.variable("a").as_int(), 2,
              "the first stack never absorbs the second");
  check_equal(stuck.variable("b").as_int(), 0,
              "a stack at slot 0 is outside the group lookup");

  // SF_LinkItemToScript binds a physical item to a TScriptItem and back; the
  // one-argument form only detaches, and ItemInScript tells the named binding
  // from the unnamed one.
  Program links = make_program(
      "crystal = CreateQuestItem('Usl_AncientCrystal');\n"
      "a = ItemInScript(crystal);\n"
      "LinkItemToScript(crystal, binding);\n"
      "b = ItemInScript(crystal);\n"
      "c = ItemInScript(binding);\n"
      "LinkItemToScript(crystal, blank);\n"
      "d = ItemInScript(crystal);\n"
      "e = ItemInScript(binding);\n"
      "ReleaseItemFromScript(crystal);\n"
      "f = ItemInScript(crystal);\n"
      "g = ItemInScript(binding);\n"
      "ReleaseItemFromScript(binding);\n"
      "h = ItemInScript(binding);\n",
      state);
  declare(links,
          {"crystal", "a", "b", "c", "d", "e", "f", "g", "h", "binding",
           "blank"});
  links.variables()["binding"] = Value::from_dword(binding);
  links.variables()["blank"] = Value::from_dword(blank);
  links.run();
  check_equal(links.variable("a").as_int(), 0,
              "a fresh item belongs to no script item");
  check_equal(links.variable("b").as_int(), 2,
              "a named binding reports ItemInScript 2");
  check_equal(links.variable("c").as_int(), 2,
              "the binding reads its own item");
  check_equal(links.variable("d").as_int(), 1,
              "the item moves to the unnamed binding");
  check_equal(links.variable("e").as_int(), 0,
              "the old binding is left empty");
  check_equal(links.variable("f").as_int(), 0,
              "the one-argument form detaches the item");
  check_equal(links.variable("g").as_int(), 0,
              "the detached binding reads as empty");
  check_equal(links.variable("h").as_int(), 0,
              "releasing a binding twice is harmless");

  Program errors = make_program("v = AddItemToShip();", state);
  declare(errors, {"v"});
  check(throws_script_error(errors), "AddItemToShip raises on a bad arity");
  Program nil_ship = make_program("AddItemToShip(0, 1);\n", state);
  declare(nil_ship, {});
  check(throws_script_error(nil_ship), "AddItemToShip raises on a nil ship");
  Program item_in = make_program("v = ItemIn(1);\n", state);
  declare(item_in, {"v"});
  check(throws_script_error(item_in), "ItemIn raises on a bad arity");
  Program no_index = make_program("v = GetItemFromShip(1);\n", state);
  declare(no_index, {"v"});
  check(throws_script_error(no_index),
        "GetItemFromShip raises on a bad arity");
  Program no_ship = make_program("v = ShipItems();\n", state);
  declare(no_ship, {"v"});
  check(throws_script_error(no_ship), "ShipItems raises on a bad arity");
  Program no_link = make_program("LinkItemToScript();\n", state);
  check(throws_script_error(no_link),
        "LinkItemToScript raises on a bad arity");
  Program no_item = make_program("v = ItemInScript();\n", state);
  declare(no_item, {"v"});
  check(throws_script_error(no_item), "ItemInScript raises on a bad arity");
  check_equal(state.CallCount("AddItemToShip"), 8,
              "AddItemToShip records its calls");
  check_equal(state.CallCount("ShipItems"), 10, "ShipItems records its calls");
  check_equal(state.CallCount("LinkItemToScript"), 2,
              "LinkItemToScript records its calls");
}

void test_planet_shop_storage() {
  ScriptFunState state;
  const std::uint32_t player = make_state(state);
  const std::uint32_t planet = state.AddPlanet(u"Alpha");
  const std::uint32_t other_planet = state.AddPlanet(u"Beta");
  const std::uint32_t star = state.AddStar(u"Sol");
  Program program = make_program(
      "relic = CreateCustomArt('Relic', 15, 500, 3);\n"
      "quest = CreateQuestItem('Usl_Crystal');\n"
      "hull = CreateHull(2, 250, 3, 2);\n"
      "rock = CreateCustomCountableItem('Rock', 3);\n"
      "a = AddItemToPlanet(planet, relic);\n"
      "b = AddItemToPlanet(planet, quest);\n"
      "c = AddItemToPlanet(0, relic);\n"
      "d = AddItemToPlanet(planet, 0);\n"
      "e = GetItemFromPlanet(planet, 0);\n"
      "f = GetItemFromPlanet(planet, 0);\n"
      "g = GetItemFromPlanet(planet, 0);\n"
      "h = GetItemFromPlanet(0, 0);\n"
      "i = ShopItems(planet);\n"
      "j = AddItemToShop(planet, relic);\n"
      "k = AddItemToShop(planet, hull);\n"
      "l = AddItemToShop(0, hull);\n"
      "m = ShopItems(planet);\n"
      "n = ShopItems(planet, 0);\n"
      "o = ShopItems(planet, 1);\n"
      "p = ShopItems(planet, 2);\n"
      "q = ItemIn(relic, planet);\n"
      "r = ItemIn(rock, planet);\n"
      "s = GetItemFromShop(planet, 0);\n"
      "t = ShopItems(planet);\n"
      "u = GetItemFromShop(planet, hull);\n"
      "v = ShopItems(planet);\n"
      "w = GoodsAdd(planet, 0, 4);\n"
      "x = GoodsAdd(other_planet, 0, 2);\n"
      "y = ShopItems(planet, 0);\n",
      state);
  declare(program,
          {"relic", "quest", "hull", "rock", "a", "b", "c", "d", "e", "f", "g",
           "h", "i", "j", "k", "l", "m", "n", "o", "p", "q", "r", "s", "t", "u",
           "v", "w", "x", "y", "planet", "other_planet"});
  program.variables()["planet"] = Value::from_dword(planet);
  program.variables()["other_planet"] = Value::from_dword(other_planet);
  program.run();

  const std::uint32_t relic = program.variable("relic").as_dword();
  const std::uint32_t quest = program.variable("quest").as_dword();
  const std::uint32_t hull = program.variable("hull").as_dword();
  // AddItemToPlanet appends a surface loot entry and answers 1; GetItemFromPlanet
  // hands back the entry at an index and drops it, which closes the hole the way
  // the TList.Delete of the original does.
  check_equal(program.variable("a").as_int(), 1,
              "AddItemToPlanet takes the relic");
  check_equal(program.variable("b").as_int(), 1,
              "AddItemToPlanet takes the quest item too");
  check_equal(program.variable("c").as_int(), 0,
              "AddItemToPlanet answers 0 for a nil planet");
  check_equal(program.variable("d").as_int(), 0,
              "AddItemToPlanet answers 0 for a nil item");
  check_equal(program.variable("e").as_dword(), relic,
              "GetItemFromPlanet hands back the first entry");
  check_equal(program.variable("f").as_dword(), quest,
              "GetItemFromPlanet hands back the next one");
  check_equal(program.variable("g").as_dword(), 0,
              "GetItemFromPlanet answers 0 once the surface is empty");
  check_equal(program.variable("h").as_dword(), 0,
              "GetItemFromPlanet answers 0 for a nil planet");
  check_equal(program.variable("i").as_int(), 0, "the shop starts empty");
  check_equal(program.variable("j").as_int(), 1, "AddItemToShop takes the relic");
  check_equal(program.variable("k").as_int(), 1,
              "AddItemToShop takes the hull");
  check_equal(program.variable("l").as_int(), 0,
              "AddItemToShop answers 0 for a nil shop");
  check_equal(program.variable("m").as_int(), 2, "the shop holds two items");
  check_equal(program.variable("n").as_dword(), relic,
              "ShopItems reads the first shop entry");
  check_equal(program.variable("o").as_dword(), hull,
              "ShopItems reads the second shop entry");
  check_equal(program.variable("p").as_dword(), 0,
              "ShopItems answers 0 past the end of the shop");
  check_equal(program.variable("q").as_int(), 1,
              "ItemIn reports the planet shop");
  check_equal(program.variable("r").as_int(), 0,
              "ItemIn is false for an item the shop lacks");
  check_equal(program.variable("s").as_dword(), relic,
              "GetItemFromShop removes the entry at an index");
  check_equal(program.variable("t").as_int(), 1, "the shop lost one entry");
  check_equal(program.variable("u").as_dword(), hull,
              "GetItemFromShop removes an entry by item handle");
  check_equal(program.variable("v").as_int(), 0, "the shop is empty again");
  check_equal(program.variable("w").as_int(), 4,
              "GoodsAdd counts up the goods of a planet");
  check_equal(program.variable("x").as_int(), 2,
              "every planet keeps its own goods");
  check_equal(program.variable("y").as_dword(), 0,
              "GoodsAdd leaves the shop alone");
  check_equal(state.PlanetFor(planet)->goods[0].count, 4,
              "the planet goods slot really moved");
  check_equal(state.PlanetFor(other_planet)->goods[0].count, 2,
              "the second planet goods slot is separate");

  // A station ship takes GoodsAdd into its own shop slots while an ordinary ship
  // takes it into the hold, and ShipGoods clamps a removal at the empty slot and
  // prices the default cost of a purchase and of a sale the way the original
  // does.
  Program stocks = make_program(
      "ruin = BuildRuins(star, 13);\n"
      "a = GoodsAdd(ruin, 0, 5);\n"
      "b = GoodsAdd(ship, 0, 3);\n"
      "c = GoodsAdd(0, 0, 3);\n"
      "ShipGoods(ship, 0, 4);\n"
      "d = GoodsAdd(ship, 0, 0);\n"
      "ShipGoods(ship, 0, -3);\n"
      "e = GoodsAdd(ship, 0, 0);\n"
      "ShipGoods(ship, 0, -100);\n"
      "f = GoodsAdd(ship, 0, 0);\n",
      state);
  declare(stocks, {"ruin", "a", "b", "c", "d", "e", "f", "ship", "star"});
  stocks.variables()["ship"] = Value::from_dword(player);
  stocks.variables()["star"] = Value::from_dword(star);
  stocks.run();
  check_equal(stocks.variable("a").as_int(), 5,
              "GoodsAdd counts up the shop slots of a station");
  check_equal(stocks.variable("b").as_int(), 3,
              "GoodsAdd counts up the cargo of a ship");
  check_equal(stocks.variable("c").as_int(), 0,
              "GoodsAdd leaves a nil object alone");
  check_equal(stocks.variable("d").as_int(), 7,
              "ShipGoods buys at the market price of the goods kind");
  check_equal(stocks.variable("e").as_int(), 4,
              "ShipGoods sells three units of the hold");
  check_equal(stocks.variable("f").as_int(), 0,
              "ShipGoods clamps a removal at the empty hold");
  const ShipInfo* ship = state.FindShip(player);
  check(ship != nullptr, "the test state resolves the player ship");
  check_equal(ship->cargo_goods[0].total_cost, 0,
              "ShipGoods prices a purchase at the market and a sale at the "
              "average of the hold");

  // The player storage merges a stack of one ItemType and a stack that
  // CanMerge with the entry already left at the same location, and keeps
  // everything else as an entry of its own.
  ScriptFunState storage;
  make_state(storage);
  Program store = make_program(
      "food = CreateGoods(0, 5);\n"
      "food2 = CreateGoods(0, 3);\n"
      "med = CreateGoods(1, 2);\n"
      "rock = CreateCustomCountableItem('Rock', 4);\n"
      "rock2 = CreateCustomCountableItem('Rock', 2);\n"
      "ore = CreateCustomCountableItem('Ore', 1);\n"
      "nodes = CreateNodes(5, 1);\n"
      "nodes2 = CreateNodes(3, 2);\n"
      "relic = CreateCustomArt('Relic', 15, 500, 3);\n"
      "AddItemToStorage(ship, food);\n"
      "AddItemToStorage(ship, food2);\n"
      "AddItemToStorage(ship, med);\n"
      "AddItemToStorage(ship, rock);\n"
      "AddItemToStorage(ship, rock2);\n"
      "AddItemToStorage(ship, ore);\n"
      "AddItemToStorage(ship, nodes);\n"
      "AddItemToStorage(ship, nodes2);\n"
      "AddItemToStorage(ship, relic);\n"
      "AddItemToStorage(0, relic);\n"
      "a = FindItemInStorage(food);\n"
      "b = ItemSize(food, 'Count');\n"
      "c = ItemCost(food);\n"
      "d = ItemSize(rock);\n"
      "e = ItemSize(ore);\n"
      "f = FindItemInStorage(med);\n"
      "g = GetItemFromStorage(0);\n"
      "h = FindItemInStorage(ore);\n"
      "i = GetItemFromStorage(5);\n"
      "j = GetItemFromStorage(5);\n",
      storage);
  declare(store,
          {"food", "food2", "med", "rock", "rock2", "ore", "nodes", "nodes2",
           "relic", "a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "ship"});
  store.variables()["ship"] = Value::from_dword(1);
  store.run();
  const std::uint32_t food = store.variable("food").as_dword();
  check_equal(store.variable("a").as_int(), 0,
              "FindItemInStorage reads the first storage entry");
  check_equal(store.variable("b").as_int(), 8,
              "the two food stacks merge into one");
  check_equal(store.variable("c").as_int(), 240,
              "the merged goods keep both prices");
  check_equal(store.variable("d").as_int(), 6,
              "the two Rock stacks merge into one");
  check_equal(store.variable("e").as_int(), 1,
              "a differently named stack stays on its own");
  check_equal(store.variable("f").as_int(), 1,
              "the medicine stack is a separate entry");
  check_equal(store.variable("g").as_dword(), food,
              "GetItemFromStorage hands back the entry and removes it");
  check_equal(store.variable("h").as_int(), 2,
              "the storage closes the hole the removal left");
  check_equal(store.variable("i").as_dword(),
              store.variable("relic").as_dword(),
              "GetItemFromStorage reads the last entry");
  check_equal(store.variable("j").as_dword(), 0,
              "GetItemFromStorage answers 0 past the end of the storage");
  check_equal(storage.storage.size(), 5,
              "the storage keeps the five entries nothing took");
  check(storage.ItemObjectFor(store.variable("food2").as_dword())->freed,
        "the absorbed food stack is freed");
  check(storage.ItemObjectFor(store.variable("rock2").as_dword())->freed,
        "the absorbed Rock stack is freed");
  check(!storage.ItemObjectFor(
            store.variable("nodes2").as_dword())->freed,
        "a protoplasm stack of another series stays alive");

  // The last branch of AddItemToStorage stores an entry only for a location, so
  // the second call below stores nothing and leaves the entry where it is.
  ScriptFunState nil_location;
  make_state(nil_location);
  Program skip = make_program(
      "relic = CreateCustomArt('Relic', 15, 500, 3);\n"
      "AddItemToStorage(ship, relic);\n"
      "AddItemToStorage(0, relic);\n"
      "a = FindItemInStorage(relic);\n"
      "b = GetItemFromStorage(1);\n",
      nil_location);
  declare(skip, {"relic", "a", "b", "ship"});
  skip.variables()["ship"] = Value::from_dword(1);
  skip.run();
  check_equal(skip.variable("a").as_int(), 0,
              "the item sits at the entry the location made");
  check_equal(skip.variable("b").as_dword(), 0,
              "the nil location stored no second entry");
  check_equal(nil_location.storage.size(), 1,
              "the nil location stored nothing");

  Program nil_shop = make_program("v = ShopItems(0);\n", state);
  declare(nil_shop, {"v"});
  check(throws_script_error(nil_shop), "ShopItems raises on a nil shop");
  Program not_a_shop = make_program("v = ShopItems(ship);\n", state);
  declare(not_a_shop, {"v", "ship"});
  not_a_shop.variables()["ship"] = Value::from_dword(player);
  check(throws_script_error(not_a_shop),
        "ShopItems raises on an object that is no shop");
  Program bad_arity = make_program("v = ShopItems();\n", state);
  declare(bad_arity, {"v"});
  check(throws_script_error(bad_arity), "ShopItems raises on a bad arity");
  Program bad_kind = make_program("v = GoodsAdd(planet, 8, 4);\n", state);
  declare(bad_kind, {"v", "planet"});
  bad_kind.variables()["planet"] = Value::from_dword(planet);
  check(throws_script_error(bad_kind),
        "GoodsAdd raises on a goods index out of range");
  Program store_arity = make_program("v = AddItemToStorage();\n", storage);
  declare(store_arity, {"v"});
  check(throws_script_error(store_arity),
        "AddItemToStorage raises on a bad arity");
  check_equal(storage.CallCount("AddItemToStorage"), 10,
              "AddItemToStorage records its calls");
  check_equal(storage.CallCount("GetItemFromStorage"), 3,
              "GetItemFromStorage records its calls");
  check_equal(state.CallCount("GoodsAdd"), 9, "GoodsAdd records its calls");
  check_equal(state.CallCount("ShopItems"), 10,
              "ShopItems records its calls");
}

void test_item_state_builtins() {
  ScriptFunState state;
  const std::uint32_t player = make_state(state);
  Program program = make_program(
      "hull = CreateHull(2, 250, 3, 2);\n"
      "food = CreateGoods(0, 4);\n"
      "a = HullHP(hull);\n"
      "HullHP(hull, 0);\n"
      "b = HullHP(hull);\n"
      "HullHP(hull, 10);\n"
      "c = HullHP(hull, 'UpTo10');\n"
      "d = HullHP(hull, 'UpTo1');\n"
      "e = HullHP(hull, 'DownTo10');\n"
      "f = HullHP(hull, 'To40');\n"
      "g = HullHP(hull, 'Plus10');\n"
      "h = HullHP(hull, 'Minus10');\n"
      "i = HullHP(hull, 'UpTo50');\n"
      "j = HullHP(hull);\n"
      "k = HullHP(ship);\n"
      "AddItemToShip(ship, hull);\n"
      "l = HullHP(ship);\n"
      "m = HullHP(hull, 7);\n"
      "n = HullHP(hull);\n"
      "o = HullHP(0);\n"
      "p = HullHP(food);\n",
      state);
  declare(program, {"hull", "food", "a", "b", "c", "d", "e", "f", "g", "h", "i",
                    "j", "k", "l", "m", "n", "o", "p", "ship"});
  program.variables()["ship"] = Value::from_dword(player);
  program.run();

  // HullHP reads the points before the second argument writes them, and the text
  // forms are percentages of the hull weight, which CreateHull set to the
  // capacity - so 'To40' is forty percent of 250, i.e. 100 points.
  check_equal(program.variable("a").as_int(), 250,
              "HullHP reads the hull points of an item");
  check_equal(program.variable("b").as_int(), 0,
              "the second argument of HullHP writes the points");
  check_equal(program.variable("c").as_int(), 10,
              "HullHP answers with the points before the write");
  check_equal(program.variable("d").as_int(), 25,
              "UpTo raises the points to ten percent of the weight");
  check_equal(program.variable("d").as_int(), 25,
              "and leaves them alone when the amount is smaller");
  check_equal(program.variable("e").as_int(), 25,
              "DownTo leaves equal points alone");
  check_equal(program.variable("f").as_int(), 25,
              "To writes the percentage of the weight");
  check_equal(program.variable("g").as_int(), 100,
              "Plus adds the percentage, capped at the weight");
  check_equal(program.variable("h").as_int(), 125,
              "Minus takes the percentage away");
  check_equal(program.variable("i").as_int(), 100,
              "UpTo raises the points again");
  check_equal(program.variable("j").as_int(), 125,
              "the hull points really moved");
  check_equal(program.variable("k").as_int(), 0,
              "HullHP answers 0 while the ship has no hull");
  check_equal(program.variable("l").as_int(), 125,
              "HullHP reads the hull a ship wears");
  check_equal(program.variable("m").as_int(), 125,
              "the numeric form writes the points");
  check_equal(program.variable("n").as_int(), 7,
              "the hull points follow the numeric write");
  check_equal(program.variable("o").as_int(), 0,
              "HullHP answers 0 for a nil object");
  check_equal(program.variable("p").as_int(), 0,
              "HullHP answers 0 for an object that is no hull");
  check(state.ItemObjectFor(program.variable("hull").as_dword())->equipped_flag,
        "AddItemToShip raises the equip flag");

  ScriptFunState flags;
  make_state(flags);
  Program states = make_program(
      "relic = CreateCustomArt('Relic', 15, 500, 3);\n"
      "food = CreateGoods(0, 4);\n"
      "a = NoDropItem(relic);\n"
      "b = NoDropItem(relic, 1);\n"
      "c = NoDropItem(relic);\n"
      "d = NoDropItem(relic, 0);\n"
      "e = NoDropItem(relic);\n"
      "f = NoDropItem(0);\n"
      "g = ItemIsInUse(food);\n"
      "h = ItemIsInUse(0);\n"
      "i = ItemIsInUse(relic);\n"
      "j = ItemIsInUse(relic, ship, 1);\n"
      "k = ItemIsInUse(relic);\n",
      flags);
  declare(states,
          {"relic", "food", "a", "b", "c", "d", "e", "f", "g", "h", "i", "j",
           "k", "ship"});
  states.variables()["ship"] = Value::from_dword(1);
  states.run();
  // NoDropItem is a query in its one-argument form and a write in its second,
  // and ItemIsInUse answers AssignedSlotData + 1 for equipped equipment and
  // raises the flag of the three-argument form without touching a slot.
  check_equal(states.variable("a").as_int(), 0, "an item drops by default");
  check_equal(states.variable("b").as_int(), 0,
              "NoDropItem answers with the flag before the write");
  check_equal(states.variable("c").as_int(), 1, "NoDropItem writes the flag");
  check_equal(states.variable("d").as_int(), 1,
              "the flag clears on a zero second argument");
  check_equal(states.variable("e").as_int(), 0, "the flag is clear");
  check_equal(states.variable("f").as_int(), 0,
              "NoDropItem answers 0 for a nil item");
  check_equal(states.variable("g").as_int(), 0,
              "ItemIsInUse answers 0 for an item that is no equipment");
  check_equal(states.variable("h").as_int(), 0,
              "ItemIsInUse answers 0 for a nil item");
  check_equal(states.variable("i").as_int(), 0,
              "an unequipped item reports 0");
  check_equal(states.variable("j").as_int(), 0,
              "the setter form answers before it equips");
  check_equal(states.variable("k").as_int(), 1,
              "the three-argument form equips into slot zero");

  // GetNodesFromShip walks the hold downwards, counts the protoplasm stacks and
  // spends a requested remaining count out of them; a positive request answers
  // with the nodes left over and a nil one with the total.
  ScriptFunState nodes;
  const std::uint32_t node_player = make_state(nodes);
  Program gather = make_program(
      "rock = CreateNodes(5, 1);\n"
      "ore = CreateNodes(3, 2);\n"
      "hull = CreateHull(2, 250, 3, 2);\n"
      "AddItemToShip(ship, rock);\n"
      "AddItemToShip(ship, ore);\n"
      "AddItemToShip(ship, hull);\n"
      "a = GetNodesFromShip(ship);\n"
      "b = GetNodesFromShip(ship, 3);\n"
      "c = ShipItems(ship);\n"
      "d = GetNodesFromShip(ship, 2);\n"
      "e = GetNodesFromShip(ship);\n"
      "f = GetNodesFromShip(ship, 2, 1);\n"
      "g = GetNodesFromShip(ship, 1, 2);\n"
      "h = ItemSize(rock, 'Count');\n"
      "i = ItemCost(rock);\n"
      "j = GetNodesFromShip(ship);\n",
      nodes);
  declare(gather, {"rock", "ore", "hull", "a", "b", "c", "d", "e", "f", "g",
                   "h", "i", "j", "ship"});
  gather.variables()["ship"] = Value::from_dword(node_player);
  gather.run();
  check_equal(gather.variable("a").as_int(), 8,
              "GetNodesFromShip counts every node of the hold");
  check_equal(gather.variable("b").as_int(), 0,
              "a request that empties a stack spends it entirely");
  check_equal(gather.variable("c").as_int(), 2,
              "only the second stack leaves the hold");
  check_equal(gather.variable("d").as_int(), 0,
              "a partial request answers with nothing left over");
  check_equal(gather.variable("e").as_int(), 3,
              "the first stack lost the nodes it gave away");
  check_equal(gather.variable("f").as_int(), 0,
              "a series argument spends from that series only");
  check_equal(gather.variable("g").as_int(), 1,
              "a request no stack can serve answers with the whole request");
  check_equal(gather.variable("h").as_int(), 1,
              "the stack count follows the removal");
  check_equal(gather.variable("i").as_int(), 10,
              "the price follows the stack count");
  check_equal(gather.variable("j").as_int(), 1, "one node is left");

  // DropItemInSystem drops an item into Star.Items in its short form and starts
  // a moving entry in its long one, answering the index of that entry.
  ScriptFunState drops;
  make_state(drops);
  const std::uint32_t drop_star = drops.AddStar(u"Sol");
  Program fall = make_program(
      "relic = CreateCustomArt('Relic', 15, 500, 3);\n"
      "food = CreateGoods(0, 4);\n"
      "a = DropItemInSystem(star, relic, 3, 4);\n"
      "b = DropItemInSystem(0, relic, 3, 4);\n"
      "c = DropItemInSystem(star, relic, 3, 4, 9.5, 11.25);\n"
      "d = DropItemInSystem(star, food, 1, 1, 2.5, 3.5);\n"
      "e = ItemIn(relic, star);\n"
      "f = ItemIn(food, star);\n",
      drops);
  declare(fall, {"relic", "food", "a", "b", "c", "d", "e", "f", "star"});
  fall.variables()["star"] = Value::from_dword(drop_star);
  fall.run();
  check_equal(fall.variable("a").as_int(), 0,
              "the short form of DropItemInSystem leaves the result empty");
  check_equal(fall.variable("b").as_int(), 0,
              "a nil star drops nothing");
  check_equal(fall.variable("c").as_int(), 0,
              "the first moving entry sits at index 0");
  check_equal(fall.variable("d").as_int(), 1,
              "the second moving entry sits at index 1");
  check_equal(fall.variable("e").as_int(), 1,
              "the short form puts the item in Star.Items");
  check_equal(fall.variable("f").as_int(), 0,
              "a moving item is not in Star.Items");
  const StarInfo* system = drops.StarFor(drop_star);
  check(system != nullptr, "the test state resolves the star");
  check_equal(system->moving_items.size(), 2, "both moving entries are kept");
  check_equal(system->moving_items[0].item,
              fall.variable("relic").as_dword(),
              "the first moving entry carries the relic");
  check(system->moving_items[1].destination_x == 2.5f &&
            system->moving_items[1].destination_y == 3.5f,
        "the moving entry remembers the destination");

  Program bad_arity = make_program("v = HullHP();\n", state);
  declare(bad_arity, {"v"});
  check(throws_script_error(bad_arity), "HullHP raises on a bad arity");
  Program bad_key = make_program("v = HullHP(hull, 'Bogus');\n", state);
  declare(bad_key, {"v", "hull"});
  bad_key.variables()["hull"] = Value::from_dword(
      program.variable("hull").as_dword());
  check(throws_script_error(bad_key), "HullHP raises on an unknown key");
  Program bad_ship = make_program("v = ShipGoods(0, 0, 1);\n", state);
  declare(bad_ship, {"v"});
  check(throws_script_error(bad_ship), "ShipGoods raises on a nil ship");
  Program bad_nodes = make_program("v = GetNodesFromShip(0);\n", state);
  declare(bad_nodes, {"v"});
  check(throws_script_error(bad_nodes),
        "GetNodesFromShip raises on a nil ship");
  Program bad_drop = make_program("v = DropItemInSystem(star, 1);\n", drops);
  declare(bad_drop, {"v", "star"});
  bad_drop.variables()["star"] = Value::from_dword(drop_star);
  check(throws_script_error(bad_drop), "DropItemInSystem raises on a bad arity");
  check_equal(state.CallCount("HullHP"), 19, "HullHP records its calls");
  check_equal(state.CallCount("GoodsAdd"), 0, "GoodsAdd is a no-op here");
  check_equal(state.CallCount("AddItemToShip"), 1,
              "AddItemToShip records its calls");
  check_equal(drops.CallCount("DropItemInSystem"), 4,
              "DropItemInSystem records its calls");
  check_equal(nodes.CallCount("GetNodesFromShip"), 7,
              "GetNodesFromShip records its calls");
}

// A MicroModuls fixture whose block names sort differently from the order they
// are written in, so the tests also cover the LoadMicroModuleConfiguration sort.
// The 200 block sorts last, so the D28 additions do not move the indices the
// D27 assertions read.
srhd::resources::ConfigTree make_micro_language() {
  srhd::resources::ConfigTree language;
  language.parse_text(
      "MicroModuls {\n"
      "  100~ {\n"
      "    Name = Last\n"
      "    Priority = 7\n"
      "    bonExtraAkrinEff = 200\n"
      "    bonExtraAkrinPenalty = -100\n"
      "  }\n"
      "  10~ {\n"
      "    Name = Middle\n"
      "    Priority = 50\n"
      "    Special = 1\n"
      "    CustomTag = Shared\n"
      "    Color = 1,2,3\n"
      "    SeparatedNumbers = 1\n"
      "    ExText = <ExCount> x <bonSpeed>\n"
      "    bonSpeed = 20\n"
      "  }\n"
      "  2~ {\n"
      "    Name = First\n"
      "    CustomTag = Shared\n"
      "    Text = <clr>First<clrEnd> <bonSpeed>\n"
      "  }\n"
      "  200~ {\n"
      "    Name = Far\n"
      "    Priority = 10\n"
      "    RacialRestriction = 1\n"
      "  }\n"
      "}\n");
  return language;
}

void test_micro_module_builtins() {
  ScriptFunState state;
  make_state(state);
  state.micro_module_templates = srhd::game::config::load_micro_module_templates(
      make_micro_language());
  Program program = make_program(
      "n = BonusCount();\n"
      "p = BonusPriority(0);\n"
      "s = BonusIsSpecial(0);\n"
      "nm = BonusName(0);\n"
      "cn = BonusNumInCfg(0);\n"
      "cn2 = BonusNumInCfg(-1);\n"
      "v = BonusValue(2, 2);\n"
      "v2 = BonusValue(2, 29);\n"
      "v3 = BonusValue(2, 30);\n"
      "v4 = BonusValue(1, 2);\n"
      "f1 = FindBonusByName('Middle');\n"
      "f2 = FindBonusByName('Nope');\n"
      "f3 = FindBonusByCustomTag('Shared');\n"
      "f4 = FindBonusByCustomTag('Shared', 1);\n"
      "f5 = FindBonusByCustomTag('Shared', 2);\n"
      "f6 = FindBonusByCustomTag('Missing');\n"
      "f7 = FindBonusByNameInCfg('100');\n"
      "f8 = FindBonusByNameInCfg('7');\n"
      "t = BonusCustomTag(0);\n"
      "t2 = BonusCustomTag(2);\n",
      state);
  declare(program, {"n", "p", "s", "nm", "cn", "cn2", "v", "v2", "v3", "v4",
                    "f1", "f2", "f3", "f4", "f5", "f6", "f7", "f8", "t", "t2"});
  program.run();

  // The sort puts block 2 first, block 10 second, block 100 third and the 200
  // block last, whatever order the configuration writes them in.
  check_equal(program.variable("n").as_int(), 4,
              "BonusCount answers the template count");
  check_equal(program.variable("p").as_int(), 100,
              "BonusPriority answers the default for a block without Priority");
  check_equal(program.variable("s").as_int(), 0,
              "BonusIsSpecial answers 0 for a block without Special");
  check_text(program.variable("nm").as_string(), "First",
             "BonusName answers the name of the first sorted template");
  check_text(program.variable("cn").as_string(), "2",
             "BonusNumInCfg answers the configuration block name");
  check_text(program.variable("cn2").as_string(), "",
             "BonusNumInCfg(-1) answers the empty string");
  check_equal(program.variable("v").as_int(), 0,
              "BonusValue answers 0 for a bonus the block does not set");
  check_equal(program.variable("v2").as_int(), 20000,
              "BonusValue answers the Akrin efficiency scaled by 100");
  check_equal(program.variable("v3").as_int(), -10000,
              "BonusValue answers the Akrin penalty scaled and signed");
  check_equal(program.variable("v4").as_int(), 20,
              "BonusValue reads bonSpeed");
  check_equal(program.variable("f1").as_int(), 1,
              "FindBonusByName finds the middle template");
  check_equal(program.variable("f2").as_int(), -1,
              "FindBonusByName answers -1 for an unknown name");
  check_equal(program.variable("f3").as_int(), 0,
              "FindBonusByCustomTag answers the first tagged template");
  check_equal(program.variable("f4").as_int(), 1,
              "the occurrence argument steps through the tagged templates");
  check_equal(program.variable("f5").as_int(), -1,
              "an occurrence past the last tag answers -1");
  check_equal(program.variable("f6").as_int(), -1,
              "an unknown tag answers -1");
  check_equal(program.variable("f7").as_int(), 2,
              "FindBonusByNameInCfg finds the block by its name");
  check_equal(program.variable("f8").as_int(), -1,
              "FindBonusByNameInCfg answers -1 for a name that is no block");
  check_text(program.variable("t").as_string(), "Shared",
             "BonusCustomTag answers the tag of the template");
  check_text(program.variable("t2").as_string(), "",
             "BonusCustomTag answers the empty string without a tag");

  Program bad_index = make_program("v = BonusName(4);\n", state);
  declare(bad_index, {"v"});
  check(throws_script_error(bad_index),
        "BonusName raises for an index past the table");
  Program bad_kind = make_program("v = BonusValue(0, 43);\n", state);
  declare(bad_kind, {"v"});
  check(throws_script_error(bad_kind),
        "BonusValue raises for a bonus kind past TEquipmentBonusKind");
  Program bad_arity = make_program("v = BonusPriority();\n", state);
  declare(bad_arity, {"v"});
  check(throws_script_error(bad_arity), "BonusPriority raises on a bad arity");
  check_equal(state.CallCount("BonusName"), 2, "BonusName records its calls");
  check_equal(state.CallCount("FindBonusByCustomTag"), 4,
              "FindBonusByCustomTag records its calls");
  check_equal(state.CallCount("BonusCount"), 1, "BonusCount records its calls");

  // A run without the localization data gets an empty table, which is what the
  // slice does until a caller loads CFG/<Lang>/Lang.dat.
  ScriptFunState bare;
  make_state(bare);
  Program empty = make_program(
      "n = BonusCount();\n"
      "f = FindBonusByName('Middle');\n",
      bare);
  declare(empty, {"n", "f"});
  empty.run();
  check_equal(empty.variable("n").as_int(), 0,
              "BonusCount answers 0 without a configuration");
  check_equal(empty.variable("f").as_int(), -1,
              "FindBonusByName answers -1 without a configuration");
}

// SF_BuildListOfMMByPriority and SF_BonusText, the pair the mission scripts use
// to fill a rewards array and render it: the first picks the templates whose
// Priority falls inside a band, the second turns an index back into localized
// text.
void test_micro_module_text_builtins() {
  ScriptFunState state;
  make_state(state);
  state.micro_module_templates = srhd::game::config::load_micro_module_templates(
      make_micro_language());
  Program program = make_program(
      "n = BuildListOfMMByPriority(list, 0, 100);\n"
      "i0 = list[0];\n"
      "i1 = list[1];\n"
      "n2 = BuildListOfMMByPriority(list, 100, 0);\n"
      "j0 = list[0];\n"
      "j1 = list[1];\n"
      "n3 = BuildListOfMMByPriority(list, 0, 100, 0);\n"
      "k1 = list[1];\n"
      "n4 = BuildListOfMMByPriority(list, 51, 99);\n"
      "e0 = list[0];\n"
      "t = BonusText(0);\n"
      "t2 = BonusText(1, 3);\n"
      "t3 = BonusText(9);\n"
      "t4 = BonusText(-1);\n",
      state);
  declare(program, {"n", "i0", "i1", "n2", "j0", "j1", "n3", "k1", "n4", "e0",
                    "t", "t2", "t3", "t4", "list"});
  program.run();

  // Sorted order is First(2), Middle(10), Last(100), Far(200).  Middle is
  // special and Far carries a racial restriction, so a default call answers the
  // two remaining templates.
  check_equal(program.variable("n").as_int(), 2,
              "BuildListOfMMByPriority counts the templates inside the band");
  check_equal(program.variable("i0").as_int(), 0,
              "the first reward is the First template");
  check_equal(program.variable("i1").as_int(), 2,
              "the second reward is the Last template");
  check_equal(program.variable("n2").as_int(), 2,
              "reversed band arguments are swapped, not rejected");
  check_equal(program.variable("j0").as_int(), 0,
              "the swapped call fills the same list");
  check_equal(program.variable("j1").as_int(), 2,
              "the swapped call fills the same list");
  check_equal(program.variable("n3").as_int(), 3,
              "ExcludeRacial = 0 keeps the racial template");
  check_equal(program.variable("k1").as_int(), 2,
              "the racial template lands after the non-special ones");
  check_equal(program.variable("n4").as_int(), 0,
              "an empty band answers a count of 0");
  check(program.variable("e0").is_empty(),
        "the single element of an empty band is an empty value");

  check_text(program.variable("t").as_string(),
             "<color=255,240,100>First</color> "
             "<color=255,240,100>--</color>",
             "BonusText expands the Text block and an absent bonus reads --");
  check_text(program.variable("t2").as_string(),
             "<color=1,2,3><color=255,240,100>3</color> x "
             "<color=255,240,100>+60</color></color>",
             "BonusText with a count scales ExText and wraps it in the block "
             "colour");
  check_text(program.variable("t3").as_string(), "",
             "BonusText answers the empty string for an index past the table");
  check_text(program.variable("t4").as_string(), "",
             "BonusText answers the empty string for a negative index");
  check_equal(state.CallCount("BuildListOfMMByPriority"), 4,
              "BuildListOfMMByPriority records its calls");
  check_equal(state.CallCount("BonusText"), 4, "BonusText records its calls");

  Program bad_arity = make_program("t = BonusText();\n", state);
  declare(bad_arity, {"t"});
  check(throws_script_error(bad_arity), "BonusText raises on a bad arity");
  Program bad_band = make_program("n = BuildListOfMMByPriority(list, 0);\n",
                                 state);
  declare(bad_band, {"n", "list"});
  check(throws_script_error(bad_band),
        "BuildListOfMMByPriority raises on a bad arity");

  // A run without the localization data has no table, so the band is empty and
  // the text answers nothing.
  ScriptFunState bare;
  make_state(bare);
  Program empty = make_program(
      "n = BuildListOfMMByPriority(list, 0, 100);\n"
      "t = BonusText(0);\n",
      bare);
  declare(empty, {"n", "t", "list"});
  empty.run();
  check_equal(empty.variable("n").as_int(), 0,
              "an empty table answers a count of 0");
  check_text(empty.variable("t").as_string(), "",
             "BonusText answers nothing without a configuration");
}

// D30 equipment bindings.  A Normal and a Special template, both fitting a
// hull, so SpecialToEquipment and ModuleToEquipment move the item's two module
// slots and CreateEquipmentWithSpecial builds a special hull.
void test_equipment_special_builtins() {
  ScriptFunState state;
  const std::uint32_t player = make_state(state);
  srhd::resources::ConfigTree language;
  language.parse_text(
      "MicroModuls {\n"
      "  1~ {\n"
      "    Name = Normal\n"
      "    Size = 150\n"
      "    Cost = 200\n"
      "    bonHull = 30\n"
      "    Equipments = Hull\n"
      "  }\n"
      "  2~ {\n"
      "    Name = Special\n"
      "    Special = 1\n"
      "    Size = 200\n"
      "    Cost = 400\n"
      "    bonHull = 50\n"
      "    Equipments = Hull\n"
      "  }\n"
      "}\n");
  state.micro_module_templates =
      srhd::game::config::load_micro_module_templates(language);
  Program program = make_program(
      "hull = CreateHull(2, 100, 3, 2);\n"
      "own0 = ShipSpecialBonuses(pl, 0);\n"
      "ShipSpecialBonuses(pl, 0, 7);\n"
      "own1 = ShipSpecialBonuses(pl, 0);\n"
      "total = ShipSpecialBonuses(pl, 0, 'Total');\n"
      "ItemImprovement(hull, 2);\n"
      "SpecialToEquipment(1, hull);\n"
      "SpecialToEquipment(-1, hull);\n"
      "ModuleToEquipment(0, hull);\n"
      "eq = CreateEquipmentWithSpecial(1, 20, 1, 2);\n",
      state);
  declare(program, {"hull", "own0", "own1", "total", "eq"});
  program.variables()["pl"] = Value::from_dword(player);
  program.run();

  check_equal(program.variable("own0").as_int(), 0,
              "ShipSpecialBonuses reads a zero own bonus before any write");
  check_equal(program.variable("own1").as_int(), 7,
              "ShipSpecialBonuses stores the written value");
  check_equal(program.variable("total").as_int(), 7,
              "ShipSpecialBonuses 'Total' with an empty inventory equals the own bonus");

  const std::uint32_t hull_handle = program.variable("hull").as_dword();
  const ScriptItemObject* hull = state.ItemObjectFor(hull_handle);
  if (hull == nullptr) {
    check(false, "CreateHull produced an item");
    return;
  }
  // ItemImprovement ikMajor adds SeededRandomIntRange(3, 4, id * 254571) armor
  // with id = 1, i.e. 4; ModuleToEquipment then adds the Normal template's
  // bonHull of 30 and rescales the weight by its Size of 150.
  check_equal(hull->armor, 34, "ItemImprovement and ModuleToEquipment grow Armor");
  check_equal(hull->weight, 150, "ModuleToEquipment rescales the weight by Size");
  check_equal(hull->micro_module_index, 1,
              "ModuleToEquipment stores the zero-based index one-based");
  check_equal(hull->special_module_index, 0,
              "SpecialToEquipment(-1) removes the special module");

  const std::uint32_t eq_handle = program.variable("eq").as_dword();
  const ScriptItemObject* eq = state.ItemObjectFor(eq_handle);
  if (eq == nullptr) {
    check(false, "CreateEquipmentWithSpecial produced an item");
    return;
  }
  check_equal(eq->item_type, k_item_type_hull,
              "CreateEquipmentWithSpecial picks t_Hull from the Equipments mask");
  check_equal(eq->special_module_index, 2,
              "CreateEquipmentWithSpecial applies the template one-based");
  check_equal(eq->hull_type, k_hull_type_special,
              "a special hull becomes htSpecial");
  check_equal(eq->weight, 40,
              "a special hull takes the template Size into its weight");
  check_equal(eq->hull_points, 40,
              "a special hull resets HullPoints to its weight");
}

// D31 ship improvement.  A fresh hull carries RandomState 0, whose first
// NextRandomUnitFloat is 5671/10011001 ~ 0.0006, below the phase-one 0.5 gate,
// so ImproveRandomEquipment picks the equipped hull and grows its Armor.
void test_ship_improve_items() {
  ScriptFunState state;
  const std::uint32_t player = make_state(state);
  ShipInfo* ship = state.ShipFor(player);
  if (ship == nullptr) {
    check(false, "make_state produced a player ship");
    return;
  }
  const std::uint32_t hull =
      state.AddItemObject(ScriptItemClass::kHull, k_item_type_hull);
  ScriptItemObject* hull_obj = state.ItemObjectFor(hull);
  hull_obj->weight = 100;
  hull_obj->hull_points = 100;
  hull_obj->owner = 2;  // oiHuman, inside the Maloc..Gaal owner range
  hull_obj->cost = 1000;
  ship->inventory.push_back(hull);
  ship->equipped_hull = hull;
  ship->random_state = 0;
  state.galaxy_tech_level = 7;

  Program program = make_program("r = ShipImproveItems(pl, 1);\n", state);
  declare(program, {"r"});
  program.variables()["pl"] = Value::from_dword(player);
  program.run();

  check_equal(program.variable("r").as_int(), 0, "ShipImproveItems answers 0");
  check(hull_obj->armor > 0,
        "ShipImproveItems improved the equipped hull's Armor");
  check(state.CallCount("ShipImproveItems") == 1,
        "ShipImproveItems records its call");
}

void test_ship_improve_items_zero_count() {
  ScriptFunState state;
  const std::uint32_t player = make_state(state);
  ShipInfo* ship = state.ShipFor(player);
  if (ship == nullptr) {
    check(false, "make_state produced a player ship");
    return;
  }
  const std::uint32_t hull =
      state.AddItemObject(ScriptItemClass::kHull, k_item_type_hull);
  ScriptItemObject* hull_obj = state.ItemObjectFor(hull);
  hull_obj->weight = 100;
  hull_obj->hull_points = 100;
  hull_obj->owner = 2;
  hull_obj->cost = 1000;
  ship->inventory.push_back(hull);
  ship->equipped_hull = hull;
  Program program = make_program("r = ShipImproveItems(pl, 0);\n", state);
  declare(program, {"r"});
  program.variables()["pl"] = Value::from_dword(player);
  program.run();
  check_equal(hull_obj->armor, 0,
              "ShipImproveItems with count 0 leaves the hull untouched");
}

// D32 star neighbourhood.  Four stars at (0,0), (30,40), (60,80) and (100,0):
// distances from the first are 0, 50, 100, 100, so the two far stars tie and keep
// creation order.
void test_star_neighbourhood() {
  ScriptFunState state;
  make_state(state);
  const std::uint32_t s0 = state.AddStar(u"A", 0, 0);
  state.AddStar(u"B", 30, 40);   // handle s1
  state.AddStar(u"C", 60, 80);   // handle s2
  const std::uint32_t s3 = state.AddStar(u"D", 100, 0);
  const std::uint32_t s1 =
      state.stars[1].handle;

  Program program = make_program(
      "count = GalaxyStars();\n"
      "self0 = StarNearbyStars(s0, 0);\n"
      "near1 = StarNearbyStars(s0, 1);\n"
      "dist1 = StarNearbyStarsDist(s0, 1);\n"
      "dist2 = StarNearbyStarsDist(s0, 2);\n"
      "dist3 = StarNearbyStarsDist(s0, 3);\n"
      "enemyNone = DistToNearestEnemySystem(s0);\n"
      "cf0 = StarCustomFaction(s3);\n"
      "StarCustomFaction(s3, 'Foo');\n"
      "cf1 = StarCustomFaction(s3);\n",
      state);
  declare(program, {"count", "self0", "near1", "dist1", "dist2", "dist3",
                    "enemyNone", "cf0", "cf1"});
  program.variables()["s0"] = Value::from_dword(s0);
  program.variables()["s3"] = Value::from_dword(s3);
  program.run();

  check_equal(program.variable("count").as_int(), 4,
              "GalaxyStars answers the star count");
  check_equal(program.variable("self0").as_dword(), s0,
              "StarNearbyStars index 0 is the star itself");
  check_equal(program.variable("near1").as_dword(), s1,
              "StarNearbyStars index 1 is the nearest star");
  check_equal(program.variable("dist1").as_int(), 50,
              "the nearest distance is 50");
  check_equal(program.variable("dist2").as_int(), 100,
              "the second distance is 100");
  check_equal(program.variable("dist3").as_int(), 100,
              "the tied third distance is 100");
  check_equal(program.variable("enemyNone").as_int(), -1,
              "a galaxy without an enemy star answers -1");
  check_text(program.variable("cf0").as_string(), "",
             "a star starts without a custom faction");
  check_text(program.variable("cf1").as_string(), "Foo",
             "StarCustomFaction writes the faction back");

  // A Dominator at distance 50 becomes the nearest enemy system.
  state.stars[1].control_faction = k_star_faction_dominators;
  Program enemy = make_program("e = DistToNearestEnemySystem(s0);\n", state);
  declare(enemy, {"e"});
  enemy.variables()["s0"] = Value::from_dword(s0);
  enemy.run();
  check_equal(enemy.variable("e").as_int(), 50,
              "the Dominator star at distance 50 is the nearest enemy");
}

// D33 ship service: cargo free space, fuel level and the repair pass.
void test_ship_service() {
  ScriptFunState state;
  const std::uint32_t player = make_state(state);
  ShipInfo* ship = state.ShipFor(player);
  if (ship == nullptr) {
    check(false, "make_state produced a player ship");
    return;
  }
  const std::uint32_t hull =
      state.AddItemObject(ScriptItemClass::kHull, k_item_type_hull);
  const std::uint32_t gear =
      state.AddItemObject(ScriptItemClass::kEquipment, 45);  // radar
  const std::uint32_t art =
      state.AddItemObject(ScriptItemClass::kArtefact, 10);
  state.ItemObjectFor(hull)->weight = 100;
  ship->inventory.push_back(hull);
  ship->equipped_hull = hull;
  {
    ScriptItemObject* item = state.ItemObjectFor(gear);
    item->weight = 20;
    item->equipped_flag = true;
    item->broken = true;
    item->condition_percent = 40;
  }
  {
    ScriptItemObject* item = state.ItemObjectFor(art);
    item->weight = 5;
    item->equipped_flag = true;
    item->broken = true;
    item->condition_percent = 40;
  }
  ship->inventory.push_back(gear);
  ship->artefacts.push_back(art);
  ship->cargo_goods[0].count = 10;
  ship->fuel = 5;
  ship->fuel_capacity = 50;

  Program program = make_program(
      "free = ShipFreeSpace(pl);\n"
      "fuel0 = ShipFuel(pl);\n"
      "ShipFuel(pl, -5);\n"
      "fuelNeg = ShipFuel(pl);\n"
      "ShipFuel(pl, 7);\n"
      "fuel7 = ShipFuel(pl);\n"
      "ShipRefuel(pl);\n"
      "fuelFull = ShipFuel(pl);\n"
      "ShipRepairEq(pl);\n",
      state);
  declare(program,
          {"free", "fuel0", "fuelNeg", "fuel7", "fuelFull"});
  program.variables()["pl"] = Value::from_dword(player);
  program.run();

  check_equal(program.variable("free").as_int(), 65,
              "ShipFreeSpace is hull weight minus carried items and goods");
  check_equal(program.variable("fuel0").as_int(), 5, "ShipFuel reads the level");
  check_equal(program.variable("fuelNeg").as_int(), 0,
              "ShipFuel clamps a negative level to zero");
  check_equal(program.variable("fuel7").as_int(), 7, "ShipFuel writes the level");
  check_equal(program.variable("fuelFull").as_int(), 50,
              "ShipRefuel fills the tanks to capacity");
  const ScriptItemObject* gear_obj = state.ItemObjectFor(gear);
  const ScriptItemObject* art_obj = state.ItemObjectFor(art);
  check(!gear_obj->broken && gear_obj->condition_percent == 100,
        "ShipRepairEq repairs the equipped equipment");
  check(!art_obj->broken && art_obj->condition_percent == 100,
        "ShipRepairEq repairs the equipped artefact");
}

// D34 pirate status and text tags.
void test_pirate_status_and_tags() {
  ScriptFunState state;
  const std::uint32_t player = make_state(state);
  const std::uint32_t pirate = state.AddShip(u"Pirate1");
  ShipInfo* ship = state.ShipFor(player);
  state.ShipFor(pirate)->owner = k_owner_pirate;

  Program program = make_program(
      "RaisePirateRank(pl);\n"
      "RaisePirateRank(pl);\n"
      "RaisePirateRank(pl, 9);\n"
      "clanP = ShipInPirateClan(pl);\n"
      "clanX = ShipInPirateClan(px);\n"
      "fear = ShipInFear(pl);\n"
      "t = DeleteTags(tagged);\n",
      state);
  declare(program, {"clanP", "clanX", "fear", "t"});
  program.variables()["pl"] = Value::from_dword(player);
  program.variables()["px"] = Value::from_dword(pirate);
  program.variables()["tagged"] =
      Value::from_string("x<color=1,2,3>y</color>z");
  program.run();

  check_equal(ship->pirate_rank, 9,
              "RaisePirateRank writes an explicit rank verbatim");
  check_equal(program.variable("clanP").as_dword(), 0,
              "the player with no clan answers 0");
  check_equal(program.variable("clanX").as_dword(), 1,
              "a pirate-owned ship answers 1");
  check_equal(program.variable("fear").as_int(), 0,
              "ShipInFear answers 0 by default");
  check_text(program.variable("t").as_string(), "xyz",
             "DeleteTags drops every complete tag");

  // The auto increment stops at seven, and InFear reads the field.
  ship->pirate_rank = 7;
  ship->in_fear = true;
  Program cap = make_program(
      "RaisePirateRank(pl);\n"
      "fear = ShipInFear(pl);\n",
      state);
  declare(cap, {"fear"});
  cap.variables()["pl"] = Value::from_dword(player);
  cap.run();
  check_equal(ship->pirate_rank, 7, "RaisePirateRank stops at seven");
  check_equal(cap.variable("fear").as_int(), 1,
              "ShipInFear reads the InFear flag");
}

// D35 galaxy/planet queries and simple flags.
void test_galaxy_planet_queries() {
  ScriptFunState state;
  const std::uint32_t player = make_state(state);
  const std::uint32_t s0 = state.AddStar(u"S0", 0, 0);
  state.AddStar(u"S1", 10, 0);
  state.AddStar(u"S2", 20, 0);
  state.stars[1].control_faction = k_star_faction_dominators;
  state.stars[2].custom_faction = u"Pirates";
  const std::uint32_t p_maloc = state.AddPlanet(u"PM");
  state.PlanetFor(p_maloc)->star = static_cast<std::int32_t>(s0);
  state.PlanetFor(p_maloc)->owner = 0;  // oiMaloc
  const std::uint32_t p_kling = state.AddPlanet(u"PK");
  state.PlanetFor(p_kling)->star = static_cast<std::int32_t>(s0);
  state.PlanetFor(p_kling)->owner = 5;  // oiDominator
  const std::uint32_t p_none = state.AddPlanet(u"PN");
  state.PlanetFor(p_none)->star = static_cast<std::int32_t>(s0);
  state.PlanetFor(p_none)->owner = 6;  // oiUninhabited
  const std::uint32_t hull =
      state.AddItemObject(ScriptItemClass::kHull, k_item_type_hull);
  state.ItemObjectFor(hull)->hull_type = 3;
  ShipInfo* ship = state.ShipFor(player);
  ship->inventory.push_back(hull);
  ship->equipped_hull = hull;
  ship->pilot_race = 2;

  Program program = make_program(
      "f1 = FindPlanet(s0, 'NotMaloc,NotKling', 0, 100);\n"
      "f2 = FindPlanet(s0, 'NotMaloc,NotKling,NotNone', 0, 100);\n"
      "cs0 = ControlledSystems(0);\n"
      "cs1 = ControlledSystems(1);\n"
      "nl0 = NoLanding(pm);\n"
      "NoLanding(pm, 1);\n"
      "nl1 = NoLanding(pm);\n"
      "nj0 = NoJump();\n"
      "NoJump(1);\n"
      "nj1 = NoJump();\n"
      "ht0 = HullType(hull);\n"
      "HullType(hull, 5);\n"
      "ht1 = HullType(hull);\n"
      "htShip = HullType(pl);\n"
      "pr0 = ShipPilotRace(pl);\n"
      "ShipPilotRace(pl, 3);\n"
      "pr1 = ShipPilotRace(pl);\n",
      state);
  declare(program, {"f1", "f2", "cs0", "cs1", "nl0", "nl1", "nj0", "nj1",
                    "ht0", "ht1", "htShip", "pr0", "pr1"});
  program.variables()["s0"] = Value::from_dword(s0);
  program.variables()["pm"] = Value::from_dword(p_maloc);
  program.variables()["hull"] = Value::from_dword(hull);
  program.variables()["pl"] = Value::from_dword(player);
  program.run();

  check_equal(program.variable("f1").as_dword(), p_none,
              "FindPlanet picks the only non-excluded planet");
  check_equal(program.variable("f2").as_dword(), 0u,
              "FindPlanet with every planet excluded answers 0");
  check_equal(program.variable("cs0").as_int(), 1,
              "ControlledSystems counts the coalition star");
  check_equal(program.variable("cs1").as_int(), 1,
              "ControlledSystems counts the Dominator star");
  check_equal(program.variable("nl0").as_int(), 0,
              "NoLanding starts clear");
  check_equal(program.variable("nl1").as_int(), 1,
              "NoLanding writes the block");
  check_equal(program.variable("nj0").as_int(), 0, "NoJump starts clear");
  check_equal(program.variable("nj1").as_int(), 1, "NoJump writes the block");
  check_equal(program.variable("ht0").as_int(), 3, "HullType reads the hull");
  check_equal(program.variable("ht1").as_int(), 5, "HullType writes the hull");
  check_equal(program.variable("htShip").as_int(), 5,
              "HullType reads the hull through the ship");
  check_equal(program.variable("pr0").as_int(), 2, "ShipPilotRace reads the race");
  check_equal(program.variable("pr1").as_int(), 3, "ShipPilotRace writes the race");
}

// D36 space geometry: Dist, Angle and Dist2Star over ships, stars and a planet.
void test_space_distances() {
  ScriptFunState state;
  make_state(state);
  const std::uint32_t s0 = state.AddStar(u"S0", 0, 0);
  const std::uint32_t s1 = state.AddStar(u"S1", 30, 40);
  const std::uint32_t planet = state.AddPlanet(u"Orbiting");
  state.PlanetFor(planet)->star = static_cast<std::int32_t>(s0);
  state.PlanetFor(planet)->orbit_radius = 100.0;
  state.PlanetFor(planet)->orbit_angle_degrees = 90.0;
  // Ship handles 1..3 exist from make_state.
  state.ShipFor(1)->x = 0;
  state.ShipFor(1)->y = 0;
  state.ShipFor(2)->x = 30;
  state.ShipFor(2)->y = 40;
  state.ShipFor(3)->x = 10;
  state.ShipFor(3)->y = 0;

  Program program = make_program(
      "d12 = Dist(a, b);\n"
      "bear = Angle(c, a);\n"
      "dsq = Dist2Star(s0, s1);\n"
      "dp = Dist(a, orb);\n"
      "dnil = Dist(0, a);\n",
      state);
  declare(program, {"d12", "bear", "dsq", "dp", "dnil"});
  program.variables()["a"] = Value::from_dword(1);
  program.variables()["b"] = Value::from_dword(2);
  program.variables()["c"] = Value::from_dword(3);
  program.variables()["s0"] = Value::from_dword(s0);
  program.variables()["s1"] = Value::from_dword(s1);
  program.variables()["orb"] = Value::from_dword(planet);
  program.run();

  check_equal(program.variable("d12").as_int(), 50,
              "Dist of a 3-4-5 ship pair is 50");
  check_equal(program.variable("bear").as_int(), 90,
              "Angle reads the bearing from the second object to the first");
  check_equal(static_cast<std::int64_t>(program.variable("dsq").as_float()), 2500,
              "Dist2Star is the squared star distance");
  check_equal(program.variable("dp").as_int(), 100,
              "Dist to a planet on its orbit is the orbit radius at 90 degrees");
  check_equal(program.variable("dnil").as_int(), 0,
              "Dist with a nil object answers 0");
}

// D37 rank, pirate and prisoner status.
void test_rank_and_pirate_status() {
  ScriptFunState state;
  const std::uint32_t player = make_state(state);
  const std::uint32_t pirate = state.AddShip(u"Raider");
  ShipInfo* raider = state.ShipFor(pirate);
  raider->type_id = k_ship_type_pirate;
  raider->owner = k_owner_pirate;
  raider->pirate_type = 2;
  raider->planet = 1;

  Program program = make_program(
      "clan0 = ShipInPirateClan(pl);\n"
      "ShipJoinsClan(pl);\n"
      "clan1 = ShipInPirateClan(pl);\n"
      "rk = ShipRank(pl);\n"
      "ShipRankPoints(pl, 300);\n"
      "rp = ShipRankPoints(pl);\n"
      "nrp = ShipNextRankPoints(pl);\n"
      "prp = ShipPirateRankPoints(px);\n"
      "ShipPirateRankPoints(px, 250);\n"
      "prp2 = ShipPirateRankPoints(px);\n"
      "nprp = ShipNextPirateRankPoints(px);\n"
      "pt = PirateType(px);\n"
      "onside = ShipOnSidePirateClan(px);\n"
      "term = ShipInPrison(px);\n"
      "ShipInPrison(px, 5);\n"
      "term2 = ShipInPrison(px);\n"
      "pw0 = PirateWin();\n"
      "PirateWin(3);\n"
      "pw1 = PirateWin();\n",
      state);
  declare(program, {"clan0", "clan1", "rk", "rp", "nrp", "prp", "prp2",
                    "nprp", "pt", "onside", "term", "term2", "pw0", "pw1"});
  program.variables()["pl"] = Value::from_dword(player);
  program.variables()["px"] = Value::from_dword(pirate);
  program.run();

  check_equal(program.variable("clan0").as_dword(), 0,
              "the player starts outside a pirate clan");
  check_equal(program.variable("clan1").as_dword(), 1,
              "ShipJoinsClan sets the player's PirateClanReal");
  check_equal(program.variable("rk").as_int(), 0, "ShipRank reads the rank");
  check_equal(program.variable("rp").as_int(), 300, "ShipRankPoints round-trips");
  check_equal(program.variable("nrp").as_int(), 100,
              "ShipNextRankPoints at rank 0 is 100");
  check_equal(program.variable("prp").as_dword(), 0u,
              "ShipPirateRankPoints starts at 0");
  check_equal(program.variable("prp2").as_dword(), 250u,
              "ShipPirateRankPoints round-trips");
  check_equal(program.variable("nprp").as_int(), 100,
              "ShipNextPirateRankPoints at rank 0 is 100");
  check_equal(program.variable("pt").as_int(), 2, "PirateType reads PirateType");
  check_equal(program.variable("onside").as_dword(), 1u,
              "ShipOnSidePirateClan sees the pirate owner");
  check_equal(program.variable("term").as_int(), 0,
              "ShipInPrison starts at 0");
  check_equal(program.variable("term2").as_int(), 5,
              "ShipInPrison writes the prison term");
  check_equal(program.variable("pw0").as_int(), 0, "PirateWin starts at 0");
  check_equal(program.variable("pw1").as_int(), 3, "PirateWin writes the type");
}

// D38 holes: create, count, index and per-field access.
void test_holes() {
  ScriptFunState state;
  make_state(state);
  const std::uint32_t s1 = state.AddStar(u"HoleA", 0, 0);
  const std::uint32_t s2 = state.AddStar(u"HoleB", 100, 0);
  state.turn = 7;

  Program program = make_program(
      "h = HoleCreate2(s1, s2, 'map1');\n"
      "n = GalaxyHoles();\n"
      "h0 = GalaxyHoles(0);\n"
      "cnt = StarHoles(s1);\n"
      "hs = StarHoles(s1, 0);\n"
      "a1 = HoleStar1(h);\n"
      "a2 = HoleStar2(h);\n"
      "x1 = HoleX1(h);\n"
      "x2 = HoleX2(h);\n"
      "y1 = HoleY1(h);\n"
      "t = HoleTurnCreate(h);\n"
      "m = HoleMap(h);\n"
      "HoleMap(h, 'map2');\n"
      "m2 = HoleMap(h);\n",
      state);
  declare(program, {"h", "n", "h0", "cnt", "hs", "a1", "a2", "x1", "x2", "y1",
                    "t", "m", "m2"});
  program.variables()["s1"] = Value::from_dword(s1);
  program.variables()["s2"] = Value::from_dword(s2);
  program.run();

  const std::uint32_t hole = program.variable("h").as_dword();
  check_equal(program.variable("n").as_int(), 1, "GalaxyHoles counts the hole");
  check_equal(program.variable("h0").as_dword(), hole,
              "GalaxyHoles(0) returns the hole handle");
  check_equal(program.variable("cnt").as_int(), 1, "StarHoles counts one hole");
  check_equal(program.variable("hs").as_dword(), hole,
              "StarHoles(star, 0) returns the hole");
  check_equal(program.variable("a1").as_dword(), s1, "HoleStar1 is the entry star");
  check_equal(program.variable("a2").as_dword(), s2, "HoleStar2 is the exit star");
  check_equal(program.variable("x1").as_int(), program.variable("x2").as_int(),
              "both endpoints use the same RandomState, so X1 equals X2");
  check_equal(program.variable("t").as_int(), 7, "HoleTurnCreate is the creation turn");
  check_text(program.variable("m").as_string(), "map1", "HoleMap reads the arcade map");
  check_text(program.variable("m2").as_string(), "map2", "HoleMap writes the arcade map");
}

// D39 ship orders: takeoff flag, follow, order/data/target, move and the turn
// estimate.
void test_ship_orders() {
  ScriptFunState state;
  const std::uint32_t player = make_state(state);
  const std::uint32_t target = state.AddShip(u"FollowTarget");
  ShipInfo* ship = state.ShipFor(player);
  ship->x = 0;
  ship->y = 0;
  ship->speed = 9;

  Program program = make_program(
      "t0 = ShipIsTakeoff(pl);\n"
      "ShipOrder(pl, 5);\n"
      "t1 = ShipIsTakeoff(pl);\n"
      "o1 = ShipOrder(pl);\n"
      "OrderFollowShip(pl, px, 3, 1);\n"
      "o2 = ShipOrder(pl);\n"
      "ob = ShipOrderObj(pl);\n"
      "d1 = ShipOrderData1(pl);\n"
      "d2 = ShipOrderData2(pl);\n"
      "OrderMove(pl, 30, 40, 1);\n"
      "o3 = ShipOrder(pl);\n"
      "dx = ShipOrder(pl, 'X');\n"
      "dy = ShipOrder(pl, 'Y');\n"
      "tt = ShipTurnBeforeEndOrder(pl);\n"
      "OrderNone(pl);\n"
      "o4 = ShipOrder(pl);\n",
      state);
  declare(program, {"t0", "t1", "o1", "o2", "ob", "d1", "d2", "o3", "dx",
                    "dy", "tt", "o4"});
  program.variables()["pl"] = Value::from_dword(player);
  program.variables()["px"] = Value::from_dword(target);
  program.run();

  check_equal(program.variable("t0").as_int(), 0, "ShipIsTakeoff starts false");
  check_equal(program.variable("t1").as_int(), 1,
              "ShipOrder(5) makes ShipIsTakeoff true");
  check_equal(program.variable("o1").as_int(), 5, "ShipOrder reads soTakeoff");
  check_equal(program.variable("o2").as_int(), 6, "OrderFollowShip sets soFollowShip");
  check_equal(program.variable("ob").as_dword(), target,
              "OrderFollowShip sets OrderTarget");
  check_equal(program.variable("d1").as_int(), 3, "OrderFollowShip stores the mode");
  check_equal(program.variable("d2").as_int(), 0, "the high word starts at 0");
  check_equal(program.variable("o3").as_int(), 1, "OrderMove sets soMove");
  check_equal(static_cast<std::int64_t>(program.variable("dx").as_float()), 30,
              "ShipOrder 'X' reads the move destination");
  check_equal(static_cast<std::int64_t>(program.variable("dy").as_float()), 40,
              "ShipOrder 'Y' reads the move destination");
  check_equal(program.variable("tt").as_int(), 6,
              "ShipTurnBeforeEndOrder is round(dist / (speed+1)) + 1");
  check_equal(program.variable("o4").as_int(), 0, "OrderNone clears the order");
}

// D40 skills, career status, statistics and end-game state.
void test_skills_status_stats() {
  ScriptFunState state;
  const std::uint32_t player = make_state(state);
  const std::uint32_t star = state.AddStar(u"BattleStar", 0, 0);
  state.stars[0].battle = 2;

  Program program = make_program(
      "ShipSkill(pl, 'Accuracy', 8);\n"
      "acc = ShipSkill(pl, 'Accuracy');\n"
      "ShipSkill(pl, 3, -2);\n"
      "tr = ShipSkill(pl, 3);\n"
      "ShipStatus(pl, 0, 2);\n"
      "cs = ShipStatus(pl, 0);\n"
      "ShipStatistic(pl, 0, 5);\n"
      "k0 = ShipStatistic(pl, 0);\n"
      "ShipStatistic(pl, 9, 7);\n"
      "tl = ShipStatistic(pl, 9);\n"
      "ShipStatistic(pl, 11, 42);\n"
      "ct = ShipStatistic(pl, 11);\n"
      "ShipStatistic(pl, 13, 3);\n"
      "cp = ShipStatistic(pl, 13);\n"
      "ShipStatistic(pl, 7, 4);\n"
      "bhole = ShipStatistic(pl, 7);\n"
      "sb = StarBattle(st);\n"
      "AutoBattle(pl);\n"
      "EndGame(5);\n",
      state);
  declare(program, {"acc", "tr", "cs", "k0", "tl", "ct", "cp", "bhole", "sb"});
  program.variables()["pl"] = Value::from_dword(player);
  program.variables()["st"] = Value::from_dword(star);
  program.run();

  check_equal(program.variable("acc").as_int(), 6,
              "ShipSkill clamps a base skill to 6");
  check_equal(program.variable("tr").as_int(), 0,
              "ShipSkill clamps a base skill to 0");
  check_equal(program.variable("cs").as_int(), 2, "ShipStatus round-trips");
  check_equal(program.variable("k0").as_int(), 5, "ShipStatistic total kills round-trips");
  check_equal(program.variable("tl").as_int(), 7, "ShipStatistic trade loss round-trips");
  check_equal(program.variable("ct").as_int(), 42, "ShipStatistic creation turn round-trips");
  check_equal(program.variable("cp").as_int(), 3, "ShipStatistic contraband round-trips");
  check_equal(program.variable("bhole").as_int(), 4,
              "ShipStatistic black-hole kills work for the player");
  check_equal(program.variable("sb").as_int(), 2, "StarBattle reads the battle flag");
  check_equal(state.pending_player_follow_target, player,
              "AutoBattle stores the pending follow target");
  check_equal(state.game_end_reason, 5, "EndGame records the reason");
  check_equal(state.requested_screen, k_screen_game_end,
              "EndGame requests the game-end screen");
}

// D42 planet advancement and economy.
void test_planet_advancement() {
  ScriptFunState state;
  make_state(state);
  const std::uint32_t coalition = state.AddStar(u"Home", 0, 0);
  const std::uint32_t dominion = state.AddStar(u"Kling", 100, 0);
  state.stars[0].control_faction = 0;  // sfCoalition
  state.stars[1].control_faction = k_star_faction_dominators;
  const std::uint32_t planet_a = state.AddPlanet(u"Low");
  state.PlanetFor(planet_a)->star = static_cast<std::int32_t>(coalition);
  state.PlanetFor(planet_a)->owner = 0;
  const std::uint32_t planet_b = state.AddPlanet(u"High");
  state.PlanetFor(planet_b)->star = static_cast<std::int32_t>(coalition);
  state.PlanetFor(planet_b)->owner = 0;
  state.PlanetFor(planet_b)->invention_levels[0] = 10;  // weight 7 -> score 70
  const std::uint32_t planet_c = state.AddPlanet(u"Far");
  state.PlanetFor(planet_c)->star = static_cast<std::int32_t>(dominion);
  state.PlanetFor(planet_c)->owner = 0;

  Program program = make_program(
      "fa100 = FindPlanetByAdvancement(100, 0);\n"
      "fa0 = FindPlanetByAdvancement(0, 0);\n"
      "fb = FindPlanetByAdvancement(100, 1);\n"
      "PlanetEco(pa, 3);\n"
      "eco = PlanetEco(pa);\n",
      state);
  declare(program, {"fa100", "fa0", "fb", "eco"});
  program.variables()["pa"] = Value::from_dword(planet_a);
  program.run();

  check_equal(program.variable("fa100").as_dword(), planet_b,
              "advancement 100 picks the higher-scored planet");
  check_equal(program.variable("fa0").as_dword(), planet_a,
              "advancement 0 picks the lower-scored planet");
  check_equal(program.variable("fb").as_dword(), planet_c,
              "the faction filter keeps its own system");
  check_equal(program.variable("eco").as_int(), 3, "PlanetEco round-trips");
}

// D43 StarListToTransitPlanetList: rewrite stars to their best planet and sort.
void test_star_transit_list() {
  ScriptFunState state;
  make_state(state);
  const std::uint32_t origin = state.AddStar(u"Origin", 0, 0);
  const std::uint32_t destination = state.AddStar(u"Dest", 100, 0);
  const std::uint32_t star_a = state.AddStar(u"A", 40, 0);
  const std::uint32_t star_b = state.AddStar(u"B", 60, 0);
  const std::uint32_t planet_a = state.AddPlanet(u"PA");
  state.PlanetFor(planet_a)->star = static_cast<std::int32_t>(star_a);
  state.PlanetFor(planet_a)->owner = 0;  // oiMaloc, weight 100
  const std::uint32_t planet_b = state.AddPlanet(u"PB");
  state.PlanetFor(planet_b)->star = static_cast<std::int32_t>(star_b);
  state.PlanetFor(planet_b)->owner = 4;  // oiGaal, weight 50

  Program program = make_program(
      "list = newarray();\n"
      "ArrayAdd(list, a);\n"
      "ArrayAdd(list, b);\n"
      "ArrayAdd(list, o);\n"
      "ArrayAdd(list, d);\n"
      "n = StarListToTransitPlanetList(list, o, d, 100, 100, 100, 100, 100, 50);\n"
      "first = list[0];\n"
      "second = list[1];\n",
      state);
  declare(program, {"list", "n", "first", "second"});
  program.variables()["a"] = Value::from_dword(star_a);
  program.variables()["b"] = Value::from_dword(star_b);
  program.variables()["o"] = Value::from_dword(origin);
  program.variables()["d"] = Value::from_dword(destination);
  program.run();

  check_equal(program.variable("n").as_int(), 2,
              "the origin and destination stars drop out");
  check_equal(program.variable("first").as_dword(), planet_b,
              "the lower-weighted score sorts first");
  check_equal(program.variable("second").as_dword(), planet_a,
              "the higher score sorts second");

  Program empty = make_program(
      "only = newarray();\n"
      "ArrayAdd(only, o);\n"
      "ArrayAdd(only, d);\n"
      "m = StarListToTransitPlanetList(only, o, d, 100);\n",
      state);
  declare(empty, {"only", "m"});
  empty.variables()["o"] = Value::from_dword(origin);
  empty.variables()["d"] = Value::from_dword(destination);
  empty.run();
  check_equal(empty.variable("m").as_int(), 0,
              "a list of only origin and destination answers 0");
}

// D44 constellations over host-seeded records.
void test_constellations() {
  ScriptFunState state;
  make_state(state);
  const std::uint32_t s0 = state.AddStar(u"CS0", 0, 0);
  const std::uint32_t s1 = state.AddStar(u"CS1", 10, 0);
  const std::uint32_t s2 = state.AddStar(u"CS2", 20, 0);
  const std::uint32_t con_a = state.AddConstellation(u"Alpha");
  const std::uint32_t con_b = state.AddConstellation(u"Beta");
  state.AssignStarToConstellation(con_a, s0);
  state.AssignStarToConstellation(con_a, s1);
  state.AssignStarToConstellation(con_b, s2);
  state.ConstellationFor(con_a)->adjacent.push_back(con_b);
  state.ConstellationFor(con_a)->visible = true;

  Program program = make_program(
      "ns = GalaxySectors();\n"
      "c0 = GalaxySectors(0);\n"
      "t = StarToCon(s0);\n"
      "cs = ConStars(ca);\n"
      "st1 = ConStar(ca, 1);\n"
      "vis = SectorVisible(ca);\n"
      "near = ConNear(ca, cb);\n"
      "notnear = ConNear(cb, ca);\n"
      "nm = Name(ca);\n",
      state);
  declare(program,
          {"ns", "c0", "t", "cs", "st1", "vis", "near", "notnear", "nm"});
  program.variables()["s0"] = Value::from_dword(s0);
  program.variables()["ca"] = Value::from_dword(con_a);
  program.variables()["cb"] = Value::from_dword(con_b);
  program.run();

  check_equal(program.variable("ns").as_int(), 2, "GalaxySectors counts two");
  check_equal(program.variable("c0").as_dword(), con_a,
              "GalaxySectors(0) returns the first constellation");
  check_equal(program.variable("t").as_dword(), con_a, "StarToCon reads the star");
  check_equal(program.variable("cs").as_int(), 2, "ConStars counts the members");
  check_equal(program.variable("st1").as_dword(), s1, "ConStar(1) is the second star");
  check_equal(program.variable("vis").as_int(), 1, "SectorVisible reads the flag");
  check_equal(program.variable("near").as_int(), 1, "ConNear finds the adjacency");
  check_equal(program.variable("notnear").as_int(), 0,
              "ConNear has no reverse adjacency here");
  check_text(program.variable("nm").as_string(), "Alpha",
             "Name answers the constellation name");
}

// D45 TruceBetweenShips: mutual enemy clear, truce link, player reverse, partners.
void test_truce() {
  ScriptFunState state;
  const std::uint32_t player = make_state(state);
  const std::uint32_t e1 = state.AddShip(u"E1");
  const std::uint32_t e2 = state.AddShip(u"E2");
  const std::uint32_t p1 = state.AddShip(u"P1");
  const std::uint32_t p2 = state.AddShip(u"P2");
  ShipInfo* s_e1 = state.ShipFor(e1);
  ShipInfo* s_e2 = state.ShipFor(e2);
  ShipInfo* s_p1 = state.ShipFor(p1);
  ShipInfo* s_p2 = state.ShipFor(p2);
  ShipInfo* s_player = state.ShipFor(player);

  // Pair truce: enemies clear, TruceShip is set on the caller only.
  s_e1->enemy_ship = e2;
  s_e2->enemy_ship = e1;
  state.pending_player_follow_target = e1;
  Program pair = make_program("TruceBetweenShips(a, b);\n", state);
  pair.variables()["a"] = Value::from_dword(e1);
  pair.variables()["b"] = Value::from_dword(e2);
  pair.run();
  check_equal(s_e1->enemy_ship, 0u, "the caller's enemy link clears");
  check_equal(s_e2->enemy_ship, 0u, "the other's enemy link clears");
  check_equal(s_e1->truce_ship, e2, "the caller records the truce");
  check_equal(s_e2->truce_ship, 0u, "a non-player other does not");
  check_equal(state.pending_player_follow_target, 0u,
              "a pending follow target clears");

  // Player reverse: when the other ship is the player, both directions are set.
  s_e1->truce_ship = 0;
  s_player->truce_ship = 0;
  Program with_player = make_program("TruceBetweenShips(a, p);\n", state);
  with_player.variables()["a"] = Value::from_dword(e1);
  with_player.variables()["p"] = Value::from_dword(player);
  with_player.run();
  check_equal(s_e1->truce_ship, player, "the caller truces with the player");
  check_equal(s_player->truce_ship, e1, "the player's truce is set back");

  // Partner pair: a fighting partner pair is truced too.
  s_e1->partner = p1;
  s_e2->partner = p2;
  s_p1->enemy_ship = p2;
  s_p2->enemy_ship = p1;
  Program partners = make_program("TruceBetweenShips(a, b);\n", state);
  partners.variables()["a"] = Value::from_dword(e1);
  partners.variables()["b"] = Value::from_dword(e2);
  partners.run();
  check_equal(s_p1->enemy_ship, 0u, "the first partner's enemy clears");
  check_equal(s_p2->enemy_ship, 0u, "the second partner's enemy clears");
  check_equal(s_p1->truce_ship, p2, "the partners truce with each other");
}

// D46 talk globals, wealth and partner listing.
void test_talk_wealth_partners() {
  ScriptFunState state;
  const std::uint32_t player = make_state(state);
  const std::uint32_t ally = state.AddShip(u"Ally");
  state.ShipFor(ally)->partner = player;
  state.ShipFor(player)->wealth = 100;
  state.talk_ship = ally;
  state.talk_type = 3;

  Program program = make_program(
      "ts = GetTalkShip();\n"
      "tt = GetTalkType();\n"
      "w = ShipWealth(pl);\n"
      "n = ShipPartners(pl);\n"
      "p0 = ShipPartners(pl, 0);\n",
      state);
  declare(program, {"ts", "tt", "w", "n", "p0"});
  program.variables()["pl"] = Value::from_dword(player);
  program.run();

  check_equal(program.variable("ts").as_dword(), ally, "GetTalkShip reads the global");
  check_equal(program.variable("tt").as_int(), 3, "GetTalkType reads the global");
  check_equal(program.variable("w").as_int(), 100, "ShipWealth reads the value");
  check_equal(program.variable("n").as_int(), 1, "ShipPartners counts the partner");
  check_equal(program.variable("p0").as_dword(), ally, "ShipPartners(0) is the ally");
}

// D47 GameDateTxtByTurn over the GameTurnToDateTime epoch.
void test_game_date() {
  ScriptFunState state;
  make_state(state);
  Program program = make_program(
      "d0 = GameDateTxtByTurn(0);\n"
      "d1000 = GameDateTxtByTurn(1000);\n"
      "d1500 = GameDateTxtByTurn(1500);\n"
      "d4000 = GameDateTxtByTurn(4000);\n",
      state);
  declare(program, {"d0", "d1000", "d1500", "d4000"});
  program.run();
  check_text(program.variable("d0").as_string(), "6 March 3299",
             "turn 0 is 6 March 3299");
  check_text(program.variable("d1000").as_string(), "1 December 3301",
             "turn 1000 is 1 December 3301");
  check_text(program.variable("d1500").as_string(), "15 April 3303",
             "turn 1500 is 15 April 3303");
  check_text(program.variable("d4000").as_string(), "17 February 3310",
             "turn 4000 is 17 February 3310");
}

// D48 StartTextQuest queue and StateIs state-name matching.
void test_text_quest_and_state() {
  ScriptFunState state;
  const std::uint32_t player = make_state(state);
  state.ShipFor(player)->script_state_name = u"MS_Begin_StarMap";

  Program program = make_program(
      "q0 = StartTextQuest();\n"
      "a = StartTextQuest('Prison', 'ok', 'fail');\n"
      "b = StartTextQuest('X');\n"
      "q2 = StartTextQuest();\n"
      "s1 = StateIs(pl, 'Other', 'MS_Begin_StarMap');\n"
      "s2 = StateIs(pl, 'Nope');\n",
      state);
  declare(program, {"q0", "a", "b", "q2", "s1", "s2"});
  program.variables()["pl"] = Value::from_dword(player);
  program.run();

  check_equal(program.variable("q0").as_int(), 0, "the queue starts empty");
  check_equal(program.variable("a").as_int(), 1, "StartTextQuest answers 1 on push");
  check_equal(program.variable("b").as_int(), 1, "a second push also answers 1");
  check_equal(program.variable("q2").as_int(), 2, "the queue holds two entries");
  check_equal(state.gquest_status, 1, "StartTextQuest raises GQuestStatus");
  check(state.queued_text_quests.size() == 2 &&
            state.queued_text_quests[0].name == u"Prison" &&
            state.queued_text_quests[0].success_caption == u"ok" &&
            state.queued_text_quests[0].failure_caption == u"fail" &&
            state.queued_text_quests[1].name == u"X",
        "the queue stores the name and captions");
  check_equal(program.variable("s1").as_int(), 1,
              "StateIs matches a listed state name");
  check_equal(program.variable("s2").as_int(), 0,
              "StateIs answers 0 when none matches");
}

// D49 BuildListOfQuestPossibleLocations over host-seeded constellations.
void test_quest_locations() {
  ScriptFunState state;
  make_state(state);
  const std::uint32_t origin = state.AddStar(u"QLOrigin", 0, 0);
  const std::uint32_t c1 = state.AddStar(u"QLC1", 10, 0);
  const std::uint32_t c2 = state.AddStar(u"QLC2", 20, 0);
  state.stars[1].control_faction = k_star_faction_coalition;
  state.stars[2].control_faction = k_star_faction_coalition;
  const std::uint32_t con_a = state.AddConstellation(u"QA");
  const std::uint32_t con_b = state.AddConstellation(u"QB");
  state.AssignStarToConstellation(con_a, c1);
  state.AssignStarToConstellation(con_b, c2);
  state.ConstellationFor(con_a)->visible = true;
  state.ConstellationFor(con_b)->visible = true;

  const auto run_list = [&](const char* body) {
    Program program = make_program(body, state);
    declare(program, {"list", "n", "a0", "a1"});
    program.variables()["s0"] = Value::from_dword(origin);
    program.variables()["c2"] = Value::from_dword(c2);
    program.run();
    return program;
  };

  {
    Program p = run_list(
        "list = newarray();\n"
        "n = BuildListOfQuestPossibleLocations(list, s0, 0, 100);\n"
        "a0 = list[0];\n"
        "a1 = list[1];\n");
    check_equal(p.variable("n").as_int(), 2, "both coalition stars are listed");
    check_equal(p.variable("a0").as_dword(), c1, "the nearer star is first");
    check_equal(p.variable("a1").as_dword(), c2, "the farther star is second");
  }
  {
    Program p = run_list(
        "list = newarray();\n"
        "n = BuildListOfQuestPossibleLocations(list, s0, 0, 100, c2);\n"
        "a0 = list[0];\n");
    check_equal(p.variable("n").as_int(), 1, "an excluded star drops out");
    check_equal(p.variable("a0").as_dword(), c1, "the remaining star is c1");
  }
  state.stars[2].battle = 1;
  {
    Program p = run_list(
        "list = newarray();\n"
        "n = BuildListOfQuestPossibleLocations(list, s0, 0, 100);\n"
        "a0 = list[0];\n");
    check_equal(p.variable("n").as_int(), 1, "a star in battle drops out");
    check_equal(p.variable("a0").as_dword(), c1, "the battle-free star remains");
  }
  state.stars[2].battle = 0;
  state.ConstellationFor(con_b)->visible = false;
  {
    Program p = run_list(
        "list = newarray();\n"
        "n = BuildListOfQuestPossibleLocations(list, s0, 0, 100);\n"
        "a0 = list[0];\n");
    check_equal(p.variable("n").as_int(), 1,
                "a star in a hidden constellation drops out");
    check_equal(p.variable("a0").as_dword(), c1, "the visible star remains");
  }
}

// D51 HullDamageSuspectibility over loaded tables.
void test_hull_fragility() {
  srhd::game::item::HullFragilityTables tables;
  for (float& value : tables.by_hull_type) {
    value = 1.0f;
  }
  tables.by_hull_type[3] = 2.0f;
  tables.by_level[0][2] = 0.5f;  // energy, tech 3
  tables.by_owner[0][0] = 1.5f;  // owner 0

  ScriptFunState state;
  make_state(state);
  state.hull_fragility_tables = tables;
  const std::uint32_t hull =
      state.AddItemObject(ScriptItemClass::kHull, k_item_type_hull);
  state.ItemObjectFor(hull)->hull_type = 3;
  state.ItemObjectFor(hull)->level = 3;
  state.ItemObjectFor(hull)->owner = 0;

  Program program = make_program(
      "energy = HullDamageSuspectibility(hull, 0);\n"
      "missile = HullDamageSuspectibility(hull, 2);\n",
      state);
  declare(program, {"energy", "missile"});
  program.variables()["hull"] = Value::from_dword(hull);
  program.run();
  check_equal(program.variable("energy").as_int(), 150,
              "energy fragility is 2*0.5*1.5*100");
  check_equal(program.variable("missile").as_int(), 0,
              "a class with a zero level factor answers 0");

  ScriptFunState no_tables;
  make_state(no_tables);
  const std::uint32_t hull2 =
      no_tables.AddItemObject(ScriptItemClass::kHull, k_item_type_hull);
  Program empty = make_program(
      "f = HullDamageSuspectibility(hull, 0);\n", no_tables);
  declare(empty, {"f"});
  empty.variables()["hull"] = Value::from_dword(hull2);
  empty.run();
  check_equal(empty.variable("f").as_int(), 0,
              "without loaded tables the answer is 0");
}

// D52 achievements, TalkByAI and the small ship accessors.
// D55 special-ship getters, the takeoff request, per-faction system kills and
// the ruins modernization sponsor.
void test_special_ships_and_kills() {
  ScriptFunState state;
  const std::uint32_t player = make_state(state);
  ShipInfo* ship = state.ShipFor(player);
  ship->current_system_kills = {3, 5, 7, 9};

  // A fake Terron ship the script can name through the getter chain.  Adding
  // ships moves the vector, so the player pointer is refreshed afterwards.
  const std::uint32_t terron = state.AddShip(u"Terron");
  state.terron_ship_id = terron;
  const std::uint32_t ruins = state.AddShip(u"Ruins1");
  state.ShipFor(ruins)->is_ruins = true;
  ship = state.ShipFor(player);

  Program program = make_program(
      "t = Terron();\n"
      "k = Keller();\n"
      "b = Blazer();\n"
      "kn = ShipKillFactionInCurSystem(pl, 0);\n"
      "kd = ShipKillFactionInCurSystem(pl, 1);\n"
      "kc = ShipKillFactionInCurSystem(pl, -1);\n"
      "ShipKillFactionInCurSystem(pl, 1, 12);\n"
      "kd2 = ShipKillFactionInCurSystem(pl, 1);\n"
      "ShipKillFactionInCurSystem(pl, -1, 42);\n"
      "kc2 = ShipKillFactionInCurSystem(pl, -1);\n"
      "kn2 = ShipKillFactionInCurSystem(pl, 0);\n"
      "kout = ShipKillFactionInCurSystem(pl, 5);\n"
      "knr = ShipKillFactionInCurSystem(rn, 1);\n"
      "ExtremalTakeOff();\n"
      "m0 = RuinsAllowModernization(ru);\n"
      "RuinsAllowModernization(ru, 1);\n"
      "m1 = RuinsAllowModernization(ru);\n",
      state);
  declare(program, {"t", "k", "b", "kn", "kd", "kc", "kd2", "kc2", "kn2",
                    "kout", "knr", "m0", "m1", "pl", "rn", "ru"});
  program.variables()["pl"] = Value::from_dword(player);
  program.variables()["rn"] = Value::from_dword(0);
  program.variables()["ru"] = Value::from_dword(ruins);
  program.run();

  check_equal(program.variable("t").as_dword(), terron,
              "Terron reports the stored ship id");
  check_equal(program.variable("k").as_dword(), 0u,
              "Keller answers nil without an id");
  check_equal(program.variable("b").as_dword(), 0u,
              "Blazer answers nil without an id");
  check_equal(program.variable("kn").as_int(), 3,
              "the Normal kill slot reads back");
  check_equal(program.variable("kd").as_int(), 5,
              "the Dominator kill slot reads back");
  check_equal(program.variable("kc").as_int(), 9,
              "kind -1 reads the Custom slot");
  check_equal(program.variable("kd2").as_int(), 12,
              "the write moves the Dominator slot");
  check_equal(ship->current_system_kills[1], 12,
              "the state slot holds the written count");
  check_equal(program.variable("kc2").as_int(), 42,
              "the Custom write lands in its slot");
  check_equal(ship->current_system_kills[3], 42,
              "kind -1 writes the Custom slot");
  check_equal(program.variable("kn2").as_int(), 3,
              "the untouched Normal slot stays");
  check_equal(program.variable("kout").as_int(), 0,
              "an out-of-range kind answers zero");
  check_equal(program.variable("knr").as_int(), 0,
              "a nil ship answers zero");
  check(state.script_takeoff_requested,
        "ExtremalTakeOff sets the takeoff request");
  check_equal(program.variable("m0").as_int(), 0,
              "the sponsor defaults to false");
  check_equal(program.variable("m1").as_int(), 1,
              "the sponsor write reads back");
  check(state.ShipFor(ruins)->modernization_sponsor,
        "the ruins record holds the sponsor flag");

  // Keller and Blazer read their own ids once set.
  state.keller_ship_id = player;
  state.blazer_ship_id = player;
  Program ids = make_program(
      "k = Keller();\n"
      "b = Blazer();\n",
      state);
  declare(ids, {"k", "b"});
  ids.run();
  check_equal(ids.variable("k").as_dword(), player,
              "Keller reports its ship id");
  check_equal(ids.variable("b").as_dword(), player,
              "Blazer reports its ship id");
}

// D56 RangerBaseNodes, PlayerPirates and CanSellItem.
void test_base_nodes_and_pirate_partners() {
  ScriptFunState state;
  const std::uint32_t player = make_state(state);
  ShipInfo* ship = state.ShipFor(player);
  ship->base_nodes = 200;
  ship->type_id = static_cast<std::uint32_t>(k_ship_type_ranger);

  // Two pirates partnered to the player; PlayerPirates lists them in the order
  // the state keeps them.
  const std::uint32_t cutthroat = state.AddShip(u"Cutthroat");
  ShipInfo* pirate = state.ShipFor(cutthroat);
  pirate->type_id = static_cast<std::uint32_t>(k_ship_type_pirate);
  pirate->partner = player;
  const std::uint32_t raider = state.AddShip(u"Raider");
  pirate = state.ShipFor(raider);
  pirate->type_id = static_cast<std::uint32_t>(k_ship_type_pirate);
  pirate->partner = player;
  state.player_pirate_partners = {cutthroat, raider};

  // Adding the pirates moved the ships vector; re-resolve before asserting.
  ship = state.ShipFor(player);

  Program program = make_program(
      "n = RangerBaseNodes(pl);\n"
      "RangerBaseNodes(pl, 150);\n"
      "n2 = RangerBaseNodes(pl);\n"
      "count = PlayerPirates();\n"
      "p0 = PlayerPirates(0);\n"
      "p1 = PlayerPirates(1);\n"
      "p2 = PlayerPirates(2);\n",
      state);
  declare(program, {"n", "n2", "count", "p0", "p1", "p2", "pl"});
  program.variables()["pl"] = Value::from_dword(player);
  program.run();

  check_equal(program.variable("n").as_int(), 200,
              "RangerBaseNodes reads the stock");
  check_equal(program.variable("n2").as_int(), 150,
              "RangerBaseNodes writes the stock");
  check_equal(ship->base_nodes, 150, "the state holds the written stock");
  check_equal(program.variable("count").as_int(), 2,
              "PlayerPirates counts the list");
  check_equal(program.variable("p0").as_dword(), cutthroat,
              "PlayerPirates(0) is the first pirate");
  check_equal(program.variable("p1").as_dword(), raider,
              "PlayerPirates(1) is the second pirate");
  check_equal(program.variable("p2").as_dword(), 0u,
              "PlayerPirates answers nil past the end");

  // CanSellItem: a fresh LinkItemToScript binding can sell, a named one does
  // not by default, and the flag round-trips through both object forms.
  Program links = make_program(
      "thing = CreateQuestItem('Usl_Test');\n"
      "q0 = CanSellItem(thing);\n"
      "LinkItemToScript(thing);\n"
      "q1 = CanSellItem(thing);\n"
      "CanSellItem(thing, 0);\n"
      "q2 = CanSellItem(thing);\n",
      state);
  declare(links, {"thing", "q0", "q1", "q2"});
  links.run();
  check_equal(links.variable("q0").as_int(), 1,
              "an unbound item answers sellable");
  check_equal(links.variable("q1").as_int(), 1,
              "a fresh unnamed binding starts sellable");
  check_equal(links.variable("q2").as_int(), 0,
              "the write clears the sell flag");

  // The binding-handle form reaches the same record: a blank AddItem binding
  // starts unsellable and round-trips.
  const std::uint32_t blank = state.AddItem(std::u16string{});
  Program named = make_program(
      "q3 = CanSellItem(blank);\n"
      "CanSellItem(blank, 1);\n"
      "q4 = CanSellItem(blank);\n",
      state);
  declare(named, {"q3", "q4"});
  named.variables()["blank"] = Value::from_dword(blank);
  named.run();
  check_equal(named.variable("q3").as_int(), 0,
              "a blank binding starts unsellable");
  check_equal(named.variable("q4").as_int(), 1,
              "the binding-handle write sets it again");
  check(state.ItemFor(blank)->can_sell,
        "the state holds the restored flag");
}

// D57 the remaining corpus functions: GalaxyMoney, the AB/PB/video queues,
// PlayerQuestInProgress, ShipFace, IsFilm, OrderForsage, ShipChangeStar,
// GetRelationPlanet, ShipCalcParam, ScriptRun and DAddText.
void test_queues_and_media() {
  ScriptFunState state;
  const std::uint32_t player = make_state(state);
  ShipInfo* ship = state.ShipFor(player);
  ship->type_id = static_cast<std::uint32_t>(k_ship_type_ranger);
  const std::uint32_t star = state.AddStar(u"Sol", 10, 20);
  const std::uint32_t planet = state.AddPlanet(u"Home");
  state.PlanetFor(planet)->star = static_cast<std::int32_t>(star);
  state.PlanetFor(planet)->owner = k_owner_human;
  state.economy.average_ranger_capital = 3000;

  Program program = make_program(
      "gm = GalaxyMoney(0);\n"
      "g2 = GalaxyMoney(2, 2);\n"
      "n = CreateABShip('W01_F', 2, 150, 80, 'sniper');\n"
      "c = ConvertToABShip(pl);\n"
      "ab = StartAB('maps/test');\n"
      "abCount = StartAB();\n"
      "StartRobots('pbmap', 'Start', 'Win', 'Lose', 'Place');\n"
      "rbCount = StartRobots();\n"
      "StartVideo('intro.vdo', 'music');\n"
      "vCount = StartVideo();\n"
      "q = PlayerQuestInProgress();\n"
      "sr = ScriptRun(0, 0, 'nosuch');\n"
      "IsFilm();\n"
      "f = ShipFace(pl, 'Init');\n"
      "ShipFace(pl, 7);\n"
      "f2 = ShipFace(pl);\n"
      "of = OrderForsage(pl);\n"
      "OrderForsage(pl, 1);\n"
      "of2 = OrderForsage(pl);\n"
      "ShipChangeStar(pl, st);\n"
      "pstar = ShipStar(pl);\n"
      "rel = GetRelationPlanet(pn, pl);\n"
      "ShipCalcParam(pl);\n"
      "DAddText('Hi<clr>there<clrEnd>!');\n",
      state);
  declare(program, {"gm", "g2", "n", "c", "ab", "abCount", "rbCount", "vCount",
                    "q", "sr", "f", "f2", "of", "of2", "pstar", "rel", "pl",
                    "st", "pn"});
  program.variables()["pl"] = Value::from_dword(player);
  program.variables()["st"] = Value::from_dword(star);
  program.variables()["pn"] = Value::from_dword(planet);
  program.run();

  // Mini: 3000 * 0.01 * 1.0 = 30, under the 250 cap.  Average for owner 2
  // (human): 3000 * 0.025 * 1.0 = 75.
  check_equal(program.variable("gm").as_int(), 30,
              "GalaxyMoney mini answers the unscaled sum");
  check_equal(program.variable("g2").as_int(), 75,
              "GalaxyMoney average scales the capital");
  check_equal(state.queued_arcade_battles.size(), 1u,
              "StartAB queues one battle");
  check_equal(state.queued_arcade_battles.front().ships.size(), 2u,
              "StartAB takes the staged ships");
  check_text(
      ToUtf8(state.queued_arcade_battles.front().map_name), "maps/test",
      "StartAB records the map name");
  check_equal(state.gab_status, 1, "StartAB raises GABStatus");
  check_equal(state.staged_arcade_ships.size(), 0u,
              "the staged ships move into the battle");
  check_equal(state.queued_planetary_battles.size(), 1u,
              "StartRobots queues one battle");
  check_text(ToUtf8(state.queued_planetary_battles.front().start_text),
             "621Start", "StartRobots prefixes the default 621");
  check_equal(state.grobot_status, 1, "StartRobots raises GRobotStatus");
  check_equal(state.queued_videos.size(), 1u, "StartVideo queues one entry");
  check_equal(state.gvideo_status, 1, "StartVideo raises GVideoStatus");
  check_equal(program.variable("q").as_int(), 0,
              "PlayerQuestInProgress reports no quests");
  check_equal(program.variable("sr").as_int(), 0,
              "ScriptRun answers not running without a script host");
  check(state.CallCount("IsFilm") == 1, "IsFilm records its call");
  check_equal(program.variable("f").as_int(), -1,
              "ShipFace Init answers the unresolved portrait");
  check_equal(program.variable("f2").as_int(), 7,
              "ShipFace writes the portrait id");
  check_equal(program.variable("of").as_int(), 0,
              "OrderForsage reports the inactive afterburner");
  check_equal(program.variable("of2").as_int(), 0,
              "OrderForsage stays off without a slot");
  check(ship->afterburner_active == false,
        "the afterburner flag needs a slot");
  // Give the ship an afterburner slot and retry.
  ship->slot_counts[static_cast<std::size_t>(k_slot_afterburner)] = 1;
  Program forage = make_program("OrderForsage(pl, 1);\n"
                                "of3 = OrderForsage(pl);\n",
                                state);
  declare(forage, {"of3", "pl"});
  forage.variables()["pl"] = Value::from_dword(player);
  forage.run();
  check_equal(forage.variable("of3").as_int(), 1,
              "OrderForsage sticks with a slot");
  check(ship->afterburner_active, "the state holds the afterburner flag");
  check_equal(program.variable("pstar").as_dword(), star,
              "ShipChangeStar moves the ship");
  check_equal(ship->planet, -1, "ShipChangeStar clears the planet link");
  check_equal(program.variable("rel").as_int(), 0,
              "GetRelationPlanet answers the stored relation");
  check_equal(program.variable("rel").as_int(),
              program.variable("rel").as_int(), "GetRelationPlanet is stable");
  check_text(ToUtf8(state.dialog_text), "Hi<color=255,240,100>there</color>!",
             "DAddText folds the color shortcuts");

  // PlayerQuestInProgress with an active and then a successful quest.
  state.player_quests.push_back({planet, false});
  Program active = make_program("q1 = PlayerQuestInProgress();\n"
                                "q2 = PlayerQuestInProgress(pn);\n"
                                "q3 = PlayerQuestInProgress(0);\n",
                                state);
  declare(active, {"q1", "q2", "q3", "pn"});
  active.variables()["pn"] = Value::from_dword(planet);
  active.run();
  check_equal(active.variable("q1").as_int(), 1,
              "an unsucceeded quest is in progress");
  check_equal(active.variable("q2").as_int(), 1,
              "the planet filter matches the bound planet");
  check_equal(active.variable("q3").as_int(), 1,
              "the zero planet means no filter");
  state.player_quests.front().successful = true;
  Program done = make_program("q = PlayerQuestInProgress();\n", state);
  declare(done, {"q"});
  done.run();
  check_equal(done.variable("q").as_int(), 0,
              "a succeeded quest is not in progress");

  // StartAB with the string background form.
  Program bg = make_program("StartAB('m', 'bgmap');\n", state);
  bg.run();
  check_text(ToUtf8(state.queued_arcade_battles.back().background_map_name),
             "bgmap", "StartAB keeps the string background as a map name");
  check_equal(state.queued_arcade_battles.back().background_id, 0,
              "the string form leaves the id at zero");

  // IsFilm reads the playback flag.
  state.map_mode_playback = true;
  Program film = make_program("f = IsFilm();\n", state);
  declare(film, {"f"});
  film.run();
  check_equal(film.variable("f").as_int(), 1, "IsFilm reads the playback flag");

  // BuyDomikExtremal spawns a dominator ship on the planet.
  Program domik = make_program("d = BuyDomikExtremal(pn, 3, 1);\n", state);
  declare(domik, {"d", "pn"});
  domik.variables()["pn"] = Value::from_dword(planet);
  domik.run();
  const std::uint32_t domik_handle = domik.variable("d").as_dword();
  check(domik_handle != 0, "BuyDomikExtremal returns a ship handle");
  check_equal(state.ShipFor(domik_handle)->kling_kind, 3,
              "the spawned ship keeps the dominator kind");
  check_equal(state.ShipFor(domik_handle)->dominator_series, 1,
              "the spawned ship keeps the dominator series");
  check_equal(state.ShipFor(domik_handle)->star,
              static_cast<std::int32_t>(star),
              "the spawned ship lands on the planet's star");
  Program nil_planet = make_program("d = BuyDomikExtremal(0);\n", state);
  declare(nil_planet, {"d"});
  nil_planet.run();
  check_equal(nil_planet.variable("d").as_dword(), 0u,
              "a nil planet spawns nothing");
}

// D58 the scope constants of aScriptFun.pas:15934-16015.
void test_scope_constants() {
  ScriptFunState state;
  make_state(state);
  const auto builtins = make_script_fun_builtins(state);

  Program program = make_program(
      "a = People;\n"
      "b = Kling;\n"
      "c = PirateClan;\n"
      "d = None;\n"
      "e = ReWar;\n"
      "f = ReBest;\n"
      "g = Trader;\n"
      "h = Warrior;\n"
      "i = progIntercom;\n"
      "j = t_Weapon1;\n"
      "k = t_FuelTanks;\n"
      "l = t_ArtefactBomb;\n"
      "m = t_Ranger;\n"
      "n = t_PB;\n"
      "o = ForLiberationSystem;\n"
      "p = t_CustomWeapon;\n"
      "q = t_UselessItem;\n"
      "r = t_Weapon18;\n",
      state);
  declare(program, {"a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k",
                    "l", "m", "n", "o", "p", "q", "r"});
  program.run();

  check_equal(program.variable("a").as_int(), 2, "People is the human owner");
  check_equal(program.variable("b").as_int(), 5, "Kling is the dominator owner");
  check_equal(program.variable("c").as_int(), 7, "PirateClan is the pirate owner");
  check_equal(program.variable("d").as_int(), 6, "None is the uninhabited owner");
  check_equal(program.variable("e").as_int(), 0, "ReWar is the hostile relation");
  check_equal(program.variable("f").as_int(), 4, "ReBest is the best relation");
  check_equal(program.variable("g").as_int(), 0, "Trader is the trader career");
  check_equal(program.variable("h").as_int(), 2, "Warrior is the warrior career");
  check_equal(program.variable("i").as_int(), 5, "progIntercom is program 5");
  check_equal(program.variable("j").as_int(), 50, "t_Weapon1 is item type 50");
  check_equal(program.variable("k").as_int(), 43, "t_FuelTanks is item type 43");
  check_equal(program.variable("l").as_int(), 24, "t_ArtefactBomb is item type 24");
  check_equal(program.variable("m").as_int(), 1, "t_Ranger is ship type 1");
  check_equal(program.variable("n").as_int(), 7, "t_PB is station type 7");
  check_equal(program.variable("o").as_int(), 0, "ForLiberationSystem is award 0");
  check_equal(program.variable("p").as_int(), 68, "t_CustomWeapon is item type 68");
  check_equal(program.variable("q").as_int(), 70, "t_UselessItem is item type 70");
  check_equal(program.variable("r").as_int(), 67, "t_Weapon18 is item type 67");

  // The registry knows them as scope constants, not as functions.
  check(builtins.contains("People"), "the scope constants are in the registry");
  check(builtins.constant("People") != nullptr,
        "the constant value is reachable");
  check_equal(*builtins.constant("Kling"), 5, "Kling keeps its value");
  check(builtins.find("People") == nullptr,
        "a scope constant is not a host function");
}

// D58: the host variables of a script, the shared block of a container and the
// shared scope between the scripts of a series.
void test_host_and_shared_variables() {
  ScriptFunState state;
  make_state(state);
  const ScriptDefinition definition = load_fixture("MS_PB.scr");

  // The host variables of aScript.pas:3175-3181 are part of the local scope.
  bool saw_end_state = false;
  bool saw_cur_ship = false;
  bool saw_gab_status = false;
  for (const ScriptVariable& variable : definition.local_variables) {
    const std::string name = ToUtf8(variable.name);
    saw_end_state |= name == "EndState";
    saw_cur_ship |= name == "CurShip";
    saw_gab_status |= name == "GABStatus";
  }
  check(saw_end_state, "the script scope carries EndState");
  check(saw_cur_ship, "the script scope carries CurShip");
  check(saw_gab_status, "the script scope carries GABStatus");

  // The shared block of the container is a separate scope.
  check(!definition.shared_variables.empty(),
        "the container carries a shared variable block");

  // A program built from the definition reads the shared scope and writes it.
  std::map<std::string, Value> shared;
  seed_shared_variables(shared, definition);
  Program program = make_program(
      "v = shared_value;\n"
      "shared_value = shared_value + 1;\n",
      state);
  declare(program, {"v"});
  program.set_shared_variables(&shared);
  shared["shared_value"] = Value::from_int(41);
  program.run();
  check_equal(program.variable("v").as_int(), 41,
              "the shared scope answers a value");
  check_equal(shared["shared_value"].as_int(), 42,
              "the write lands in the shared scope");

  // A name the script never declared is created in the shared scope.
  Program fresh = make_program("brand_new = 7;\n", state);
  fresh.set_shared_variables(&shared);
  fresh.run();
  check_equal(shared["brand_new"].as_int(), 7,
              "an undeclared name is created in the shared scope");
}

// D59: the ship, star, planet and item getters the port added in this round.
void test_ship_star_planet_getters() {
  ScriptFunState state;
  const std::uint32_t player = make_state(state);
  ShipInfo* ship = state.ShipFor(player);
  ship->tech_knowledge = 4;
  ship->jump_range = 320;
  ship->free_experience = 12;
  ship->movement_direction = 45.0;
  ship->type_id = static_cast<std::uint32_t>(k_ship_type_ranger);
  ship->preferred_career = 2;

  const std::uint32_t star = state.AddStar(u"Sol", 100, 200);
  const std::uint32_t planet = state.AddPlanet(u"Home");
  state.StarFor(star)->asteroids = {11, 12};
  state.StarFor(star)->dominator_series = 2;
  state.PlanetFor(planet)->population = 500;
  state.PlanetFor(planet)->radius = 900;
  state.PlanetFor(planet)->orbit_radius = 120.5;
  state.PlanetFor(planet)->orbital_velocity = 1.5;
  state.PlanetFor(planet)->government = 3;

  // A hull and a radar for the stat getters.
  const std::uint32_t hull = state.AddItemObject(ScriptItemClass::kHull,
                                                 k_item_type_hull);
  state.ItemObjectFor(hull)->armor = 42;
  state.ItemObjectFor(hull)->hull_series = 3;
  state.ItemObjectFor(hull)->equipped_flag = true;
  const std::uint32_t radar = state.AddItemObject(ScriptItemClass::kEquipment,
                                                  k_item_type_radar);
  state.ItemObjectFor(radar)->radar_range = 2500;
  state.ItemObjectFor(radar)->equipped_flag = true;
  state.ShipFor(player)->inventory = {hull, radar};

  Program program = make_program(
      "a = ShipArmor(pl);\n"
      "t = ShipTechLevelKnowledge(pl);\n"
      "ShipTechLevelKnowledge(pl, 6);\n"
      "t2 = ShipTechLevelKnowledge(pl);\n"
      "r = ShipRadarRange(pl);\n"
      "s = ShipSlots(pl, 1);\n"
      "j = ShipJump(pl);\n"
      "e = ShipFreeExp(pl);\n"
      "sub = ShipSubType(pl);\n"
      "ip = IsPlayer(pl);\n"
      "ia = IsPlayer(0);\n"
      "sn = StarName(sr);\n"
      "sa = StarAsteroids(sr);\n"
      "ss = StarSeries(sr);\n"
      "pn2 = PlanetName(pn);\n"
      "pp = PlanetPopulation(pn);\n"
      "ps = PlanetSize(pn);\n"
      "po = PlanetOrbitRadius(pn);\n"
      "pv = PlanetOrbitalVelocity(pn);\n"
      "pg = PlanetGov(pn);\n"
      "hs = HullSeries(pl);\n"
      "sp = ShipProtectability(pl);\n"
      "sk = ShipInPlanet(pl, pn);\n"
      "sk2 = ShipInPlanet(pl, 0);\n"
      "i1 = ItemType(it);\n"
      "i2 = ItemDurability(it);\n"
      "i3 = ItemLevel(it);\n"
      "i4 = ItemCount(pl, 42);\n"
      "r1 = CountReward(pl);\n"
      "GiveReward(pl, 2, 0, 3);\n"
      "r2 = CountReward(pl);\n"
      "r3 = CountReward(pl, 0);\n",
      state);
  declare(program, {"a", "t", "t2", "r", "s", "j", "e", "st", "ip", "ia",
                    "sn", "sa", "ss", "pn2", "pp", "ps", "po", "pv", "pg",
                    "hs", "sp", "sk", "sk2", "i1", "i2", "i3", "i4", "r1",
                    "r2", "r3", "pl", "sub", "sr", "pn", "it"});
  program.variables()["pl"] = Value::from_dword(player);
  program.variables()["sr"] = Value::from_dword(star);
  program.variables()["pn"] = Value::from_dword(planet);
  program.variables()["it"] = Value::from_dword(hull);
  program.run();

  check_equal(program.variable("a").as_int(), 42, "ShipArmor reads the hull");
  check_equal(program.variable("t").as_int(), 4,
              "ShipTechLevelKnowledge reads the value");
  check_equal(program.variable("t2").as_int(), 6,
              "ShipTechLevelKnowledge writes the value");
  check_equal(program.variable("r").as_int(), 2500, "ShipRadarRange reads");
  check_equal(program.variable("j").as_int(), 320, "ShipJump reads the range");
  check_equal(program.variable("e").as_int(), 12, "ShipFreeExp reads");
  check_equal(program.variable("sub").as_int(), 2, "ShipSubType reads the career");
  check_equal(program.variable("ip").as_int(), 1, "IsPlayer knows the player");
  check_equal(program.variable("ia").as_int(), 0, "IsPlayer rejects a nil ship");
  check_text(program.variable("sn").as_string(), "Sol", "StarName reads");
  check_equal(program.variable("sa").as_int(), 2, "StarAsteroids counts");
  check_equal(program.variable("ss").as_int(), 2, "StarSeries reads");
  check_text(program.variable("pn2").as_string(), "Home", "PlanetName reads");
  check_equal(program.variable("pp").as_int(), 500, "PlanetPopulation reads");
  check_equal(program.variable("ps").as_int(), 900, "PlanetSize reads");
  check_equal(program.variable("po").as_float(), 120.5,
              "PlanetOrbitRadius reads");
  check_equal(program.variable("pv").as_float(), 1.5,
              "PlanetOrbitalVelocity reads");
  check_equal(program.variable("pg").as_int(), 3, "PlanetGov reads");
  check_equal(program.variable("hs").as_int(), 3, "HullSeries reads");
  check_equal(program.variable("sp").as_int(), 100,
              "ShipProtectability answers 100 without a defence factor");
  check_equal(program.variable("sk").as_int(), 0,
              "ShipInPlanet is false for a ship in space");
  check_equal(program.variable("sk2").as_int(), 0,
              "ShipInPlanet is false for a nil planet");
  check_equal(program.variable("i1").as_int(), k_item_type_hull,
              "ItemType reads the type");
  check_equal(program.variable("i2").as_int(), 100,
              "ItemDurability answers 100 by default");
  check_equal(program.variable("i3").as_int(), 0, "ItemLevel reads");
  check_equal(program.variable("i4").as_int(), 1, "ItemCount counts the hull");
  check_equal(program.variable("r1").as_int(), 0, "CountReward starts at zero");
  check_equal(program.variable("r2").as_int(), 3,
              "GiveReward raises the award counter");
  check_equal(program.variable("r3").as_int(), 3,
              "CountReward reads the award kind");
}

// D59: the second round of getters - equipment, rewards, player state.
void test_equipment_and_player_getters() {
  ScriptFunState state;
  const std::uint32_t player = make_state(state);
  ShipInfo* ship = state.ShipFor(player);

  const std::uint32_t engine = state.AddItemObject(ScriptItemClass::kEquipment,
                                                    k_item_type_engine);
  state.ItemObjectFor(engine)->engine_speed = 700;
  state.ItemObjectFor(engine)->custom_faction = "Maloc";
  const std::uint32_t tank = state.AddItemObject(ScriptItemClass::kEquipment,
                                                 k_item_type_fuel_tanks);
  state.ItemObjectFor(tank)->capacity = 500;
  state.ItemObjectFor(tank)->quantity = 12;

  Program program = make_program(
      "ep = EnginePower(eq);\n"
      "cf = EqCustomFaction(eq);\n"
      "cf2 = EqCustomFaction(eq, 'Gaal');\n"
      "cf3 = EqCustomFaction(eq);\n"
      "fuel = ContainerFuel(tk);\n"
      "chg = ItemCharge(tk);\n"
      "brk = ItemCanBeBroken(eq);\n"
      "GiveRewardByNom(pl, 7);\n"
      "GiveRewardByNom(pl, 7);\n"
      "GiveRewardByNom(pl, 9);\n"
      "cnt = CountRewardByNom(pl, 7);\n"
      "del = DeleteRewardByNom(pl, 7);\n"
      "cnt2 = CountRewardByNom(pl, 7);\n"
      "d = PlayerDebt();\n"
      "PlayerDebt(500);\n"
      "d2 = PlayerDebt();\n"
      "pd = PlayerDepositPercent();\n"
      "PlayerDepositPercent(5);\n"
      "pd2 = PlayerDepositPercent();\n"
      "cc1 = PlayerChameleonCharges(1);\n"
      "PlayerChameleonCharges(1, 4);\n"
      "cc2 = PlayerChameleonCharges(1);\n"
      "sb = StorageItems();\n"
      "SetData(11, 0);\n"
      "gd = GetData(0);\n",
      state);
  declare(program, {"ep", "cf", "cf2", "cf3", "fuel", "chg", "brk", "cnt",
                    "cnt2", "del", "d", "d2", "pd", "pd2", "cc1", "cc2", "sb",
                    "gd", "pl", "eq", "tk"});
  program.variables()["pl"] = Value::from_dword(player);
  program.variables()["eq"] = Value::from_dword(engine);
  program.variables()["tk"] = Value::from_dword(tank);
  program.run();

  check_equal(program.variable("ep").as_int(), 700, "EnginePower reads");
  check_text(program.variable("cf").as_string(), "Maloc",
             "EqCustomFaction reads");
  check_text(program.variable("cf3").as_string(), "Gaal",
             "EqCustomFaction writes");
  check_equal(program.variable("fuel").as_int(), 500, "ContainerFuel reads");
  check_equal(program.variable("chg").as_int(), 12, "ItemCharge reads");
  check_equal(program.variable("brk").as_int(), 1,
              "ItemCanBeBroken answers for equipment");
  check_equal(program.variable("cnt").as_int(), 2,
              "CountRewardByNom counts the named awards");
  check_equal(program.variable("del").as_int(), 1,
              "DeleteRewardByNom removes one award");
  check_equal(program.variable("cnt2").as_int(), 1,
              "one named award is left");
  check_equal(program.variable("d").as_int(), 0, "PlayerDebt starts at zero");
  check_equal(program.variable("d2").as_int(), 500, "PlayerDebt writes");
  check_equal(program.variable("pd2").as_int(), 5,
              "PlayerDepositPercent writes the rate");
  check_equal(program.variable("cc2").as_int(), 4,
              "PlayerChameleonCharges writes the series slot");
  check_equal(program.variable("sb").as_int(), 0, "StorageItems counts");
  check_equal(program.variable("gd").as_int(), 11, "SetData and GetData agree");
  check_equal(ship->reward_counts[0], 0, "the award counters stay untouched");
}

// D59: the scope of the original is covered completely - every host function
// and every scope constant of source/script/aScriptFun.pas is registered.
void test_scope_coverage() {
  ScriptFunState state;
  const auto builtins = make_script_fun_builtins(state);

  // The counts come from the original: 647 host functions in the scope
  // (aScriptFun.pas:15934-16500) and 125 constants.
  check_equal(static_cast<std::int64_t>(builtins.functions().size()), 671,
              "the port registers every host function");
  check(builtins.functions().size() >= 647,
        "the port covers the whole original scope");
  check(builtins.constants().size() >= 125,
        "the port covers every scope constant");

  // A few names from every corner of the original.
  for (const char* name :
       {"ShipArmor", "GalaxyMoney", "ItemExtraSpecialsAddByType",
        "PlayerChameleonCharges", "ShipCustomShipInfosCount",
        "StorageItemLocation", "StarAngleBetween", "GiveRewardByNom",
        "ShipPilotRace", "GalaxyDominatorResearchPercent"}) {
    check(builtins.contains(name),
          std::string("the scope carries ") + name);
  }
  for (const char* name : {"People", "Kling", "t_Weapon18", "t_ArtFastRacks",
                            "TalkPartnerRiot", "bonNull", "t_OnDeath",
                            "progIntercom"}) {
    check(builtins.contains(name),
          std::string("the scope carries the constant ") + name);
  }
}

void test_achievements_and_misc() {  ScriptFunState state;
  const std::uint32_t player = make_state(state);
  ShipInfo* ship = state.ShipFor(player);
  ship->home_planet = 123;
  ship->group = 2;
  ship->in_script = true;
  state.talk_scripted = true;

  Program program = make_program(
      "a = TalkByAI();\n"
      "hp = GetShipHomePlanet(pl);\n"
      "g = ShipGroup(pl);\n"
      "ins = ShipInCurScript(pl);\n"
      "GetAchievementHULL();\n",
      state);
  declare(program, {"a", "hp", "g", "ins"});
  program.variables()["pl"] = Value::from_dword(player);
  program.run();

  check_equal(program.variable("a").as_int(), 1, "TalkByAI reads TalkScripted");
  check_equal(program.variable("hp").as_dword(), 123u,
              "GetShipHomePlanet reads the field");
  check_equal(program.variable("g").as_int(), 2, "ShipGroup reads the group");
  check_equal(program.variable("ins").as_int(), 1,
              "ShipInCurScript reads the binding flag");
  check(state.CallCount("GetAchievementHULL") == 1,
        "the achievement call is recorded as an inert no-op");
}

// D53 travel bridge: advance_ship_orders over move/takeoff/follow and OrderJumpHole.
void test_ship_orders_advance() {
  ScriptFunState state;
  const std::uint32_t player = make_state(state);
  const std::uint32_t ally = state.AddShip(u"AdvAlly");
  state.ShipFor(ally)->x = 100;
  state.ShipFor(ally)->y = 0;
  ShipInfo* ship = state.ShipFor(player);
  ship->x = 0;
  ship->y = 0;
  ship->speed = 10;
  ship->order = k_order_move;
  ship->order_destination_x = 30;
  ship->order_destination_y = 0;
  state.advance_ship_orders();
  check_equal(ship->x, 10, "the move advances by speed");
  state.advance_ship_orders();
  state.advance_ship_orders();
  check_equal(ship->x, 30, "the move reaches the destination");
  check_equal(ship->order, 0, "the move clears the order on arrival");

  ship->order = k_order_takeoff;
  state.advance_ship_orders();
  check_equal(ship->order, 0, "a takeoff clears in one turn");

  ship->x = 0;
  ship->y = 0;
  ship->speed = 5;
  ship->order = k_order_follow_ship;
  ship->order_target = ally;
  state.advance_ship_orders();
  check_equal(ship->x, 5, "follow moves toward the target");
  check_equal(ship->order, k_order_follow_ship, "follow keeps its order");

  // OrderJumpHole picks the hole end matching the ship's star.
  const std::uint32_t star = state.AddStar(u"JumpStar", 0, 0);
  const std::uint32_t hole = state.AddHole(star, 0);
  state.HoleFor(hole)->position1_x = 40.0f;
  state.HoleFor(hole)->position1_y = 0.0f;
  ship->star = static_cast<std::int32_t>(star);
  ship->speed = 10;
  Program program = make_program("OrderJumpHole(pl, h);\n", state);
  program.variables()["pl"] = Value::from_dword(player);
  program.variables()["h"] = Value::from_dword(hole);
  program.run();
  check_equal(ship->order, k_order_jump_hole, "OrderJumpHole sets soJumpHole");
  check_equal(ship->order_data, 2u, "the exit end sets OrderStateData 2");
  check_equal(static_cast<std::int64_t>(ship->order_destination_x), 40,
              "the destination is the matching hole end");
  check_equal(ship->order_target, hole, "the hole is the order target");
}

void test_array_builtins() {
  ScriptFunState state;
  make_state(state);
  Program program = make_program(
      "n = newarray();\n"
      "c0 = ArrayDim(n);\n"
      "c1 = ArrayAdd(n, 5);\n"
      "c2 = ArrayAdd(n, 3);\n"
      "c3 = ArrayAdd(n, 9);\n"
      "c4 = ArrayDim(n);\n"
      "f3 = ArrayFind(n, 3);\n"
      "fNone = ArrayFind(n, 42);\n"
      "fString = ArrayFind(n, 'x');\n"
      "d0 = ArrayDelete(n, 0);\n"
      "d1 = ArrayDim(n);\n"
      "v0 = n[0];\n"
      "ArraySort(n);\n"
      "v1 = n[0];\n"
      "v2 = n[1];\n"
      "n = newarray();\n"
      "ArrayAdd(n, 9);\n"
      "ArrayAdd(n, 3);\n"
      "ArrayAdd(n, 5);\n"
      "ArrayAdd(n, 1);\n"
      "ArraySortPartial(2, n);\n"
      "p0 = n[0];\n"
      "p1 = n[1];\n"
      "p2 = n[2];\n"
      "p3 = n[3];\n"
      "s = newarray();\n"
      "ArrayAdd(s, 1);\n"
      "ArrayAdd(s, 3);\n"
      "ArrayAdd(s, 5);\n"
      "ArrayAdd(s, 7);\n"
      "ArrayAdd(s, 9);\n"
      "s7 = ArrayFindInSorted(s, 7);\n"
      "s8 = ArrayFindInSorted(s, 8);\n"
      "s1 = ArrayFindInSorted(s, 1);\n"
      "s9 = ArrayFindInSorted(s, 9);\n"
      "ArrayClear(n);\n"
      "cc = ArrayDim(n);\n"
      "r = newarray();\n"
      "ArrayAdd(r, 1);\n"
      "ArrayAdd(r, 2);\n"
      "ArrayAdd(r, 3);\n"
      "ArrayAdd(r, 4);\n"
      "ArrayAdd(r, 5);\n"
      "ArrayAdd(r, 6);\n"
      "ArrayAdd(r, 7);\n"
      "ArrayAdd(r, 8);\n"
      "t = newarray();\n"
      "ArrayAdd(t, 10);\n"
      "ArrayAdd(t, 20);\n"
      "ArrayAdd(t, 30);\n"
      "ArrayAdd(t, 40);\n"
      "ArrayAdd(t, 50);\n"
      "ArrayAdd(t, 60);\n"
      "ArrayAdd(t, 70);\n"
      "ArrayAdd(t, 80);\n"
      "ArrayRandomize(50, r, t, 7);\n"
      "rc = ArrayDim(r);\n",
      state);
  declare(program, {"n", "c0", "c1", "c2", "c3", "c4", "f3", "fNone",
                    "fString", "d0", "d1", "v0", "v1", "v2", "p0", "p1", "p2",
                    "p3", "s", "s7", "s8", "s1", "s9", "cc", "r", "t", "rc"});
  program.run();

  check_equal(program.variable("c0").as_int(), 0,
              "a fresh array has no cells");
  check_equal(program.variable("c1").as_int(), 1,
              "ArrayAdd returns the new count");
  check_equal(program.variable("c4").as_int(), 3,
              "ArrayDim counts the added cells");
  check_equal(program.variable("f3").as_int(), 1, "ArrayFind finds a cell");
  check_equal(program.variable("fNone").as_int(), -1,
              "ArrayFind reports a missing value");
  check_equal(program.variable("fString").as_int(), -1,
              "ArrayFind never matches another kind");
  check_equal(program.variable("d0").as_int(), 2,
              "ArrayDelete returns the new count");
  check_equal(program.variable("v0").as_int(), 3,
              "ArrayDelete drops the cell at the index");
  check_equal(program.variable("d1").as_int(), 2,
              "ArrayDim follows ArrayDelete");
  check_equal(program.variable("v1").as_int(), 3, "ArraySort orders the array");
  check_equal(program.variable("v2").as_int(), 9, "ArraySort orders the array");
  check_equal(program.variable("p0").as_int(), 9,
              "ArraySortPartial leaves the head untouched");
  check_equal(program.variable("p1").as_int(), 1,
              "ArraySortPartial bubbles the smallest cell up");
  check_equal(program.variable("p2").as_int(), 3,
              "ArraySortPartial orders the tail");
  check_equal(program.variable("p3").as_int(), 5,
              "ArraySortPartial orders the tail");
  check_equal(program.variable("s7").as_int(), 3,
              "ArrayFindInSorted finds an interior value");
  check_equal(program.variable("s8").as_int(), -1,
              "ArrayFindInSorted reports a missing value");
  check_equal(program.variable("s1").as_int(), 0,
              "ArrayFindInSorted finds the low endpoint");
  check_equal(program.variable("s9").as_int(), 4,
              "ArrayFindInSorted finds the high endpoint");
  check_equal(program.variable("cc").as_int(), 1,
              "ArrayClear keeps the native placeholder cell");
  check_equal(program.variable("rc").as_int(), 8,
              "ArrayRandomize keeps the cell count");
  const std::shared_ptr<srhd::script::ArrayData> shuffled =
      program.variable("r").as_array();
  const std::shared_ptr<srhd::script::ArrayData> paired =
      program.variable("t").as_array();
  check(shuffled != nullptr && paired != nullptr &&
            shuffled->items.size() == 8 && paired->items.size() == 8,
        "ArrayRandomize keeps both arrays");
  std::vector<int> seen;
  for (const auto& cell : shuffled->items) {
    seen.push_back(cell.as_int());
  }
  std::sort(seen.begin(), seen.end());
  bool keeps_every_cell = seen.size() == 8;
  for (std::size_t i = 0; keeps_every_cell && i < seen.size(); ++i) {
    keeps_every_cell = seen[i] == static_cast<int>(i) + 1;
  }
  check(keeps_every_cell, "ArrayRandomize keeps every cell");
  bool shuffles_in_parallel = paired != nullptr;
  for (std::size_t i = 0; shuffles_in_parallel && paired != nullptr &&
                              i < paired->items.size();
       ++i) {
    shuffles_in_parallel =
        paired->items[i].as_int() == shuffled->items[i].as_int() * 10;
  }
  check(shuffles_in_parallel,
        "ArrayRandomize shuffles parallel arrays the same way");

  const std::int32_t seeded_state = state.random_state;
  Program unseeded = make_program(
      "q = newarray();\n"
      "ArrayAdd(q, 1);\n"
      "ArrayAdd(q, 2);\n"
      "ArrayAdd(q, 3);\n"
      "ArrayAdd(q, 4);\n"
      "ArrayRandomize(20, q);\n",
      state);
  declare(unseeded, {"q"});
  unseeded.run();
  check(state.random_state != seeded_state,
        "an unseeded ArrayRandomize advances the state stream");

  const std::vector<std::string> expected = {
      "ArrayDim", "ArrayAdd", "ArrayAdd", "ArrayAdd", "ArrayDim", "ArrayFind",
      "ArrayFind", "ArrayFind", "ArrayDelete", "ArrayDim", "ArraySort",
      "ArrayAdd", "ArrayAdd", "ArrayAdd", "ArrayAdd", "ArraySortPartial",
      "ArrayAdd", "ArrayAdd", "ArrayAdd", "ArrayAdd", "ArrayAdd",
      "ArrayFindInSorted", "ArrayFindInSorted", "ArrayFindInSorted",
      "ArrayFindInSorted", "ArrayClear", "ArrayDim",
      "ArrayAdd", "ArrayAdd", "ArrayAdd", "ArrayAdd", "ArrayAdd", "ArrayAdd",
      "ArrayAdd", "ArrayAdd", "ArrayAdd", "ArrayAdd", "ArrayAdd", "ArrayAdd",
      "ArrayAdd", "ArrayAdd", "ArrayAdd", "ArrayAdd", "ArrayRandomize",
      "ArrayDim",
      "ArrayAdd", "ArrayAdd", "ArrayAdd", "ArrayAdd", "ArrayRandomize"};
  check_equal(static_cast<std::int64_t>(state.calls.size()),
              static_cast<std::int64_t>(expected.size()),
              "the array builtins are recorded in call order");
  for (std::size_t i = 0; i < expected.size() && i < state.calls.size(); ++i) {
    check_text(state.calls[i], expected[i], "array call " + std::to_string(i));
  }

  Program not_array = make_program("v = ArrayDim(5);", state);
  declare(not_array, {"v"});
  check(throws_script_error(not_array), "ArrayDim raises on a non-array");

  Program arity = make_program("v = ArrayFindInSorted(s);", state);
  declare(arity, {"v", "s"});
  check(throws_script_error(arity),
        "ArrayFindInSorted raises on a missing argument");

  Program size = make_program(
      "a = newarray(3);\n"
      "b = newarray(4);\n"
      "ArraySort(a, b);\n",
      state);
  declare(size, {"a", "b"});
  check(throws_script_error(size),
        "ArraySort raises when the arrays differ in size");
}

void test_mission_flag_builtins() {
  ScriptFunState state;
  make_state(state);
  state.turn = 12;
  const std::uint32_t planet = state.AddPlanet(u"Terron");
  state.PlanetFor(planet)->star = 1;

  const std::string source =
      std::string("BlazerLanding(3);\n"
      "BlazerSelfDestruction();\n"
      "KellerKill();\n"
      "KellerLeave();\n"
      "KellerNewResearch(5);\n"
      "TerronWeaponLock();\n"
      "TerronGrowLock();\n"
      "TerronLandingLock();\n"
      "TerronToStar();\n"
      "vShip = BuyTranclucator(%u);\n"
      "vNil = BuyTranclucator(0);\n"
      "Chameleon(1, 'GraphName');\n"
      "Chameleon(1, 'Art.Blazer');\n"
      "vGraph = Chameleon(1, 'GraphName');\n"
      "vIsChameleon = Chameleon(1);\n");
  char buffer[1024];
  std::snprintf(buffer, sizeof(buffer), source.c_str(),
                static_cast<unsigned int>(planet));
  Program built = make_program(buffer, state);
  declare(built, {"vShip", "vNil", "vGraph", "vIsChameleon"});
  built.run();

  check_equal(state.blazer_landing_planet, 3,
              "BlazerLanding stores the planet id");
  check_equal(state.blazer_self_destruct_turn, 12,
              "BlazerSelfDestruction stamps the turn");
  check(state.keller_finish_requested, "KellerKill requests the finish");
  check_equal(state.keller_leave_turn, 12, "KellerLeave stamps the turn");
  check_equal(state.keller_research_star, 5,
              "KellerNewResearch stores the research star");
  check_equal(state.terron_weapon_lock_turn, 12,
              "TerronWeaponLock stamps the turn");
  check_equal(state.terron_grow_lock_turn, 12,
              "TerronGrowLock stamps the turn");
  check_equal(state.terron_landing_lock_turn, 12,
              "TerronLandingLock stamps the turn");
  check_equal(state.terron_to_star_turn, 12, "TerronToStar stamps the turn");
  check_equal(built.variable("vShip").as_int(),
              static_cast<int>(state.ships.back().handle),
              "BuyTranclucator returns the spawned ship");
  check_equal(state.ships.back().planet, static_cast<int>(planet),
              "BuyTranclucator parks the ship on the planet");
  check_equal(built.variable("vNil").as_int(), 0,
              "BuyTranclucator returns nil for a nil planet");
  check_text(built.variable("vGraph").as_string(), "Art.Blazer",
             "Chameleon(ship, name) installs the graph");
  check(!state.ships[0].script_chameleon,
        "Chameleon(ship) clears the chameleon flag");
  check_equal(built.variable("vIsChameleon").as_int(), 0,
              "Chameleon(ship) reports no graph name");
  check(state.ships[0].graph_name == std::u16string(u"Art.Blazer"),
        "Chameleon keeps the graph name");
}

} // namespace

void test_ship_refit() {
  ScriptFunState state;
  const std::uint32_t player = make_state(state);
  Program setup = make_program(
      "hull = CreateHull(2, 250, 3, 2);\n"
      "AddItemToShip(ship, hull);\n"
      "ShipMoney(ship, 1000);\n",
      state);
  declare(setup, {"hull", "ship"});
  setup.variables()["ship"] = Value::from_dword(player);
  setup.run();
  ShipInfo* ship = state.FindShip(player);
  check(ship != nullptr, "ShipRefit resolves the ship");
  const std::uint32_t hull = ship->equipped_hull;
  check(hull != 0, "a hull is equipped for ShipRefit");
  check_equal(state.ItemObjectFor(hull)->weight, 250, "the hull starts at 250");

  Program bare = make_program("r = ShipRefit(ship);", state);
  declare(bare, {"r", "ship"});
  bare.variables()["ship"] = Value::from_dword(player);
  bare.run();
  check_equal(bare.variable("r").as_int(), 1, "ShipRefit answers 1");
  check_equal(ship->money, 1000, "ShipRefit without money keeps money");
  check_equal(state.ItemObjectFor(hull)->weight, 250,
              "ShipRefit without a hull target keeps the hull");

  Program lower = make_program("ShipRefit(ship, 100, 500);", state);
  declare(lower, {"ship"});
  lower.variables()["ship"] = Value::from_dword(player);
  lower.run();
  check_equal(ship->money, 1000, "a lower money argument is ignored");
  check_equal(state.ItemObjectFor(hull)->weight, 250,
              "a lower hull argument is ignored");

  Program raise = make_program("ShipRefit(ship, 400, 200000000);", state);
  declare(raise, {"ship"});
  raise.variables()["ship"] = Value::from_dword(player);
  raise.run();
  check_equal(state.ItemObjectFor(hull)->weight, 400,
              "a higher hull argument raises the weight");
  check_equal(state.ItemObjectFor(hull)->hull_points, 400,
              "the hull points follow the weight");
  check_equal(ship->money, 100000000, "money clamps at 100000000");

  Program negative = make_program("ShipRefit(ship, 500, -5);", state);
  declare(negative, {"ship"});
  negative.variables()["ship"] = Value::from_dword(player);
  negative.run();
  check_equal(state.ItemObjectFor(hull)->weight, 500,
              "the hull keeps rising to 500");
  check_equal(ship->money, 100000000, "a negative money argument is ignored");

  check_equal(state.CallCount("ShipRefit"), 4, "ShipRefit records calls");

  Program nil_ship = make_program("r = ShipRefit(0);", state);
  declare(nil_ship, {"r"});
  check(throws_script_error(nil_ship), "ShipRefit raises on a nil ship");
}

void test_buy_ship_builtins() {
  namespace economy = srhd::game::economy;
  ScriptFunState state;
  state.equipment.hull_base_size = 500;
  state.equipment.fuel_tanks_base_size = 40;
  state.equipment.engine_base_size = 40;
  state.equipment.engine_jump[1] = 10;
  state.equipment.engine_speed[1] = 7;
  state.equipment.radar_base_size = 30;
  state.equipment.scanner_base_size = 30;
  srhd::game::config::HullSeriesDefinition test_series;
  test_series.system_name = "Test";
  test_series.allowed_owners = 0x1F;
  test_series.allowed_ship_types = 0x3FF;
  test_series.probability_weight = 1;
  state.hull_series.series.push_back(test_series);
  const std::uint32_t star = state.AddStar(u"Sol", 10, 20);
  const auto add_planet = [&state, star](std::uint32_t owner, int race,
                                         std::uint32_t seed) {
    const std::uint32_t handle = state.AddPlanet(u"P");
    PlanetInfo* planet = state.PlanetFor(handle);
    planet->star = static_cast<std::int32_t>(star);
    planet->owner = owner;
    planet->race = race;
    planet->random_state = seed;
    return handle;
  };

  // BuyPirate on a pirate planet: stPirate, PirateType 0, owner pirate, exact
  // budget and the clan counter.
  const std::uint32_t pirate_planet = add_planet(k_owner_pirate, 2, 12345);
  std::uint32_t pirate_seed = state.PlanetFor(pirate_planet)->random_state;
  const int pirate_budget_expected =
      economy::pirate_budget(state.economy, pirate_seed, 100);
  Program pirate = make_program("h = BuyPirate(planet);", state);
  declare(pirate, {"h", "planet"});
  pirate.variables()["planet"] = Value::from_dword(pirate_planet);
  pirate.run();
  const std::uint32_t pirate_handle = pirate.variable("h").as_dword();
  check(pirate_handle != 0, "BuyPirate returns a ship");
  const ShipInfo* pirate_ship = state.ShipFor(pirate_handle);
  check(pirate_ship != nullptr, "BuyPirate ship resolves");
  check(pirate_ship->type_id == k_ship_type_pirate,
        "BuyPirate sets stPirate");
  check(pirate_ship->pirate_type == 0, "BuyPirate sets PirateType 0");
  check_equal(pirate_ship->money, pirate_budget_expected,
              "BuyPirate uses the pirate budget");
  check_equal(pirate_ship->star, static_cast<int>(star),
              "BuyPirate links the planet's star");
  check_equal(pirate_ship->planet, static_cast<int>(pirate_planet),
              "BuyPirate links the planet");
  check(pirate_ship->owner == k_owner_pirate, "BuyPirate keeps the pirate owner");
  check_equal(pirate_ship->pilot_race, 2, "BuyPirate takes the planet race");
  check_equal(state.PlanetFor(pirate_planet)->random_state, pirate_seed,
              "BuyPirate advances the planet RNG once");
  check_equal(state.pirate_clan_count, 1, "BuyPirate counts a clan pirate");
  check(pirate_ship->equipped_hull != 0, "BuyPirate equips a hull");
  check_equal(state.ItemObjectFor(pirate_ship->equipped_hull)->weight, 250,
              "the pirate hull is HullBaseSize * 0.5");
  check_equal(pirate_ship->fuel_capacity, 20, "the fuel tank is FuelBaseSize * 0.5");
  check_equal(pirate_ship->jump_range, 10, "the engine level sets the jump range");
  check_equal(pirate_ship->engine, 1, "the engine level is one");
  check(state.ItemObjectFor(pirate_ship->equipped_hull)->cost > 0,
        "the hull carries a generated cost");
  check_equal(pirate_ship->inventory.size(), 5u,
              "hull, fuel, engine, radar and scanner fill the inventory");
  bool engine_cost_ok = false;
  for (const std::uint32_t handle : pirate_ship->inventory) {
    const ScriptItemObject* item = state.ItemObjectFor(handle);
    if (item != nullptr &&
        item->item_type == static_cast<std::uint32_t>(k_item_type_engine) &&
        item->cost > 0) {
      engine_cost_ok = true;
    }
  }
  check(engine_cost_ok, "the engine item carries a generated cost");

  Program nil_pirate = make_program("h = BuyPirate(0);", state);
  declare(nil_pirate, {"h"});
  nil_pirate.run();
  check_equal(nil_pirate.variable("h").as_dword(), 0u,
              "BuyPirate on a nil planet answers 0");
  check_equal(state.pirate_clan_count, 1,
              "a nil planet does not change the counters");

  // BuyTransport kind mapping and counters.
  const std::uint32_t transport_planet = add_planet(k_owner_human, 2, 777);
  std::uint32_t transport_seed = state.PlanetFor(transport_planet)->random_state;
  const int transport_budget_expected =
      economy::transport_budget(state.economy, transport_seed, 100);
  Program transport = make_program(
      "a = BuyTransport(planet);\n"
      "b = BuyTransport(planet, 1);\n"
      "c = BuyTransport(planet, 2);\n"
      "d = BuyTransport(planet, 3);\n",
      state);
  declare(transport, {"a", "b", "c", "d", "planet"});
  transport.variables()["planet"] = Value::from_dword(transport_planet);
  transport.run();
  const ShipInfo* ta = state.ShipFor(transport.variable("a").as_dword());
  const ShipInfo* tb = state.ShipFor(transport.variable("b").as_dword());
  const ShipInfo* tc = state.ShipFor(transport.variable("c").as_dword());
  const ShipInfo* td = state.ShipFor(transport.variable("d").as_dword());
  check(ta != nullptr && tb != nullptr && tc != nullptr && td != nullptr,
        "BuyTransport returns four ships");
  check(ta->type_id == k_ship_type_transport, "BuyTransport sets stTransport");
  check_equal(ta->transport_type, k_transport_type_transport,
              "BuyTransport defaults to ttTransport");
  check_equal(tb->transport_type, k_transport_type_liner,
              "kind 1 gives ttLiner");
  check_equal(tc->transport_type, k_transport_type_diplomat,
              "kind 2 gives ttDiplomat");
  check_equal(td->transport_type, k_transport_type_transport,
              "an unknown kind falls back to ttTransport");
  check_equal(ta->money, transport_budget_expected,
              "BuyTransport uses the transport budget");
  check_equal(ta->owner, k_owner_human, "BuyTransport takes the owner race");
  check_equal(state.ItemObjectFor(ta->equipped_hull)->weight, 500,
              "a transport hull uses HullBaseSize * 1.0");
  check_equal(state.ItemObjectFor(tb->equipped_hull)->weight, 350,
              "a liner hull uses HullBaseSize * 0.7");
  check_equal(state.ItemObjectFor(ta->equipped_hull)->hull_series, 0,
              "the hull takes a series from the HullType table");
  check_equal(state.transport_count, 4u, "BuyTransport counts four ships");
  check_equal(state.PlanetFor(transport_planet)->home_transport_count, 4,
              "BuyTransport counts home transports");

  // MoneyPercent doubles the budget at the third argument.
  const std::uint32_t money_planet = add_planet(k_owner_human, 2, 555);
  state.PlanetFor(money_planet)->random_state = 555;
  Program money100 = make_program("h = BuyTransport(planet, 1, 100);", state);
  declare(money100, {"h", "planet"});
  money100.variables()["planet"] = Value::from_dword(money_planet);
  money100.run();
  const int money_100 = state.ShipFor(money100.variable("h").as_dword())->money;
  state.PlanetFor(money_planet)->random_state = 555;
  Program money200 = make_program("h = BuyTransport(planet, 1, 200);", state);
  declare(money200, {"h", "planet"});
  money200.variables()["planet"] = Value::from_dword(money_planet);
  money200.run();
  const int money_200 = state.ShipFor(money200.variable("h").as_dword())->money;
  check(money_100 > 0 && money_200 == money_100 * 2,
        "MoneyPercent 200 doubles the transport budget");

  // BuyWarrior: coalition branch builds stWarrior; pirate branch builds a
  // stPirate with PirateType 1..3.
  const std::uint32_t warrior_planet = add_planet(k_owner_human, 3, 4242);
  std::uint32_t warrior_seed = state.PlanetFor(warrior_planet)->random_state;
  const int coalition_percent = economy::faction_control_percent(
      1, static_cast<int>(state.stars.size()));
  const auto coalition_budget = economy::warrior_budget(
      state.economy, false, coalition_percent, 0, warrior_seed, 100);
  Program warrior = make_program("h = BuyWarrior(planet);", state);
  declare(warrior, {"h", "planet"});
  warrior.variables()["planet"] = Value::from_dword(warrior_planet);
  warrior.run();
  const ShipInfo* warrior_ship = state.ShipFor(warrior.variable("h").as_dword());
  check(warrior_ship != nullptr, "BuyWarrior returns a ship");
  check(warrior_ship->type_id == k_ship_type_warrior,
        "the coalition branch sets stWarrior");
  check_equal(warrior_ship->warrior_type, k_warrior_type_regular,
              "the coalition branch is a regular warrior");
  check_equal(warrior_ship->owner, k_owner_feyan,
              "the coalition warrior takes the planet race as owner");
  check_equal(warrior_ship->money, coalition_budget.budget,
              "BuyWarrior uses the coalition budget");

  state.PlanetFor(warrior_planet)->owner = k_owner_pirate;
  state.PlanetFor(warrior_planet)->random_state = 4343;
  std::uint32_t pirate_warrior_seed = 4343;
  const auto pirate_warrior_budget = economy::warrior_budget(
      state.economy, true, coalition_percent, 0, pirate_warrior_seed, 100);
  Program pirate_warrior = make_program("h = BuyWarrior(planet);", state);
  declare(pirate_warrior, {"h", "planet"});
  pirate_warrior.variables()["planet"] = Value::from_dword(warrior_planet);
  pirate_warrior.run();
  const ShipInfo* pw =
      state.ShipFor(pirate_warrior.variable("h").as_dword());
  check(pw != nullptr, "the pirate warrior resolves");
  check(pw->type_id == k_ship_type_pirate,
        "the pirate branch sets stPirate");
  check(pw->pirate_type >= 1 && pw->pirate_type <= 3,
        "the pirate warrior rolls PirateType 1..3");
  check(pw->owner == k_owner_pirate, "the pirate warrior keeps the pirate owner");
  check_equal(pw->money, pirate_warrior_budget.budget,
              "BuyWarrior uses the pirate budget");
}

void test_buy_ranger() {
  namespace economy = srhd::game::economy;
  ScriptFunState state;
  const std::uint32_t star = state.AddStar(u"Sol", 10, 20);
  const std::uint32_t planet = state.AddPlanet(u"P");
  PlanetInfo* info = state.PlanetFor(planet);
  info->star = static_cast<std::int32_t>(star);
  info->owner = k_owner_human;
  info->race = 2;
  info->random_state = 333;

  std::uint32_t seed = info->random_state;
  const int expected = economy::ranger_budget(state.economy, seed, 100);
  Program ranger = make_program("h = BuyRanger(planet);", state);
  declare(ranger, {"h", "planet"});
  ranger.variables()["planet"] = Value::from_dword(planet);
  ranger.run();
  const ShipInfo* ship = state.ShipFor(ranger.variable("h").as_dword());
  check(ship != nullptr, "BuyRanger returns a ship");
  check(ship->type_id == static_cast<std::uint32_t>(k_ship_type_ranger),
        "BuyRanger sets stRanger");
  check_equal(ship->money, expected, "BuyRanger uses the ranger budget");
  check_equal(ship->home_planet, planet, "BuyRanger links the home planet");
  check_equal(ship->planet, static_cast<int>(planet), "BuyRanger links the planet");
  check_equal(info->home_ranger_count, 1, "BuyRanger counts a home ranger");
  check_equal(state.ranger_count, 1u, "BuyRanger counts a ranger");
  int careers = 0;
  for (const auto status : ship->career_status) {
    if (status != 0) {
      ++careers;
    }
  }
  check_equal(careers, 1, "BuyRanger marks exactly one career");

  const std::array<std::uint8_t, 3> first_career = ship->career_status;
  const std::array<std::uint8_t, 6> first_skills = ship->base_skills;
  info->random_state = 333;
  Program rerun = make_program("h = BuyRanger(planet);", state);
  declare(rerun, {"h", "planet"});
  rerun.variables()["planet"] = Value::from_dword(planet);
  rerun.run();
  const ShipInfo* second = state.ShipFor(rerun.variable("h").as_dword());
  check(second != nullptr && second->career_status == first_career &&
            second->base_skills == first_skills,
        "BuyRanger is deterministic for a fixed seed");

  // current_turn >= 300 draws one unit float in the budget.
  state.economy.current_turn = 400;
  const std::uint32_t late_planet = state.AddPlanet(u"P2");
  PlanetInfo* late = state.PlanetFor(late_planet);
  late->star = static_cast<std::int32_t>(star);
  late->owner = k_owner_human;
  late->race = 2;
  late->random_state = 900;
  std::uint32_t late_seed = 900;
  const int late_expected =
      economy::ranger_budget(state.economy, late_seed, 100);
  Program late_ranger = make_program("h = BuyRanger(planet);", state);
  declare(late_ranger, {"h", "planet"});
  late_ranger.variables()["planet"] = Value::from_dword(late_planet);
  late_ranger.run();
  const ShipInfo* late_ship =
      state.ShipFor(late_ranger.variable("h").as_dword());
  check(late_ship != nullptr && late_ship->money == late_expected,
        "BuyRanger late turn uses the drawing ranger budget");
}

void test_advance_turn() {
  ScriptFunState state;
  state.AddStar(u"Dest", 10, 0);
  const std::uint32_t ship_handle = state.AddShip(u"Mover");
  ShipInfo* ship = state.ShipFor(ship_handle);
  ship->speed = 1;
  ship->order = k_order_move;
  ship->order_destination_x = 10.0f;
  ship->order_destination_y = 0.0f;
  ship->x = 0;
  ship->y = 0;
  const std::uint32_t planet = state.AddPlanet(u"Orb");
  PlanetInfo* orbit = state.PlanetFor(planet);
  orbit->orbit_angle_degrees = 350.0;
  orbit->orbital_velocity = 20.0;

  check_equal(state.turn, 0, "the turn starts at zero");
  state.advance_turn();
  check_equal(ship->x, 1, "advance_turn moves the ordered ship one unit");
  check(std::fabs(orbit->orbit_angle_degrees - 10.0) < 1e-9,
        "advance_turn rotates the planet orbit and wraps at 360");
  check_equal(state.turn, 1, "advance_turn bumps GameTurn");
  check_equal(state.current_turn, 1, "advance_turn bumps CurrentTurn");
  check_equal(state.economy.current_turn, 1,
              "advance_turn mirrors CurrentTurn into the economy");

  state.advance_turn();
  check_equal(ship->x, 2, "a second turn moves the ship again");
  check(std::fabs(orbit->orbit_angle_degrees - 30.0) < 1e-9,
        "a second turn rotates the planet again");
}

void test_takeoff_and_enter_star() {
  ScriptFunState state;
  const std::uint32_t star = state.AddStar(u"Sol", 0, 0);
  const std::uint32_t planet = state.AddPlanet(u"P");
  PlanetInfo* orbit = state.PlanetFor(planet);
  orbit->star = static_cast<std::int32_t>(star);
  orbit->orbit_radius = 100.0;
  orbit->orbit_angle_degrees = 0.0;
  orbit->random_state = 13;
  const std::uint32_t ship_handle = state.AddShip(u"Taker");
  ShipInfo* ship = state.ShipFor(ship_handle);
  ship->speed = 100;
  ship->seed = 7;
  ship->planet = static_cast<std::int32_t>(planet);

  Program takeoff = make_program("OrderTakeOff(ship);", state);
  declare(takeoff, {"ship"});
  takeoff.variables()["ship"] = Value::from_dword(ship_handle);
  takeoff.run();
  check_equal(ship->order, k_order_takeoff, "OrderTakeOff sets the takeoff order");
  check_equal(ship->last_docked_planet, planet,
              "OrderTakeOff records the planet it left");
  check(ship->movement_direction >= 0.0 && ship->movement_direction < 360.0,
        "OrderTakeOff keeps the heading in range");
  const double dx = ship->order_destination_x + 0.0;
  const double dy = ship->order_destination_y + 100.0;
  const double distance = std::sqrt(dx * dx + dy * dy);
  check(distance > 395.0 && distance < 405.0,
        "OrderTakeOff aims about 400 units from the planet");

  const std::uint32_t dest = state.AddStar(u"Dest", 30, 40);
  const std::uint32_t origin = state.AddStar(u"Origin", 0, 0);
  const std::uint32_t mover_handle = state.AddShip(u"Mover");
  ShipInfo* mover = state.ShipFor(mover_handle);
  mover->home_planet = planet;
  Program enter = make_program("MakeShipEnterStar(ship, dest, origin, 77);", state);
  declare(enter, {"ship", "dest", "origin"});
  enter.variables()["ship"] = Value::from_dword(mover_handle);
  enter.variables()["dest"] = Value::from_dword(dest);
  enter.variables()["origin"] = Value::from_dword(origin);
  enter.run();
  check_equal(mover->order, k_order_jump, "MakeShipEnterStar sets the jump order");
  check(mover->in_hyperspace, "MakeShipEnterStar enters hyperspace");
  check_equal(mover->star, static_cast<int>(dest),
              "MakeShipEnterStar moves the ship to the destination star");
  check_equal(mover->transit_origin_star, static_cast<int>(origin),
              "MakeShipEnterStar records the origin star");
  check_equal(mover->order_data, 77u, "MakeShipEnterStar stores the state word");
  check_equal(mover->planet, -1, "MakeShipEnterStar clears the planet");
  check_equal(mover->last_docked_planet, planet,
              "MakeShipEnterStar falls back to the home planet");
  check(mover->movement_direction >= 0.0 && mover->movement_direction < 360.0,
        "MakeShipEnterStar keeps the heading in range");
}

void test_can_jump_and_free_flight() {
  ScriptFunState state;
  const std::uint32_t s1 = state.AddStar(u"A", 0, 0);
  const std::uint32_t s2 = state.AddStar(u"B", 10, 0);
  const std::uint32_t s3 = state.AddStar(u"C", 30, 0);
  const std::uint32_t ship_handle = state.AddShip(u"Jumper");
  ShipInfo* ship = state.ShipFor(ship_handle);
  ship->jump_range = 15;
  ship->fuel = 12;

  Program jump = make_program(
      "a = ShipCanJump(ship, s1, s2);\n"
      "b = ShipCanJump(ship, s1, s3);\n"
      "c = ShipCanJump(ship, s1, s2, 1);\n"
      "d = ShipCanJump(ship, s1, s3, 1);\n",
      state);
  declare(jump, {"a", "b", "c", "d", "ship", "s1", "s2", "s3"});
  jump.variables()["ship"] = Value::from_dword(ship_handle);
  jump.variables()["s1"] = Value::from_dword(s1);
  jump.variables()["s2"] = Value::from_dword(s2);
  jump.variables()["s3"] = Value::from_dword(s3);
  jump.run();
  check_equal(jump.variable("a").as_int(), 1, "a reachable pair can jump");
  check_equal(jump.variable("b").as_int(), 0, "an out-of-range pair cannot jump");
  check_equal(jump.variable("c").as_int(), 1, "fuel above the distance allows it");
  check_equal(jump.variable("d").as_int(), 0, "fuel below the distance blocks it");

  ship->fuel = 5;
  Program low_fuel = make_program("e = ShipCanJump(ship, s1, s2, 1);", state);
  declare(low_fuel, {"e", "ship", "s1", "s2"});
  low_fuel.variables()["ship"] = Value::from_dword(ship_handle);
  low_fuel.variables()["s1"] = Value::from_dword(s1);
  low_fuel.variables()["s2"] = Value::from_dword(s2);
  low_fuel.run();
  check_equal(low_fuel.variable("e").as_int(), 0,
              "low fuel blocks the jump even in range");

  const std::uint32_t before = state.CallCount("ShipFreeFlight");
  Program free_flight = make_program(
      "ShipFreeFlight(ship);\n"
      "ShipFreeFlight(ship, 0);\n",
      state);
  declare(free_flight, {"ship"});
  free_flight.variables()["ship"] = Value::from_dword(ship_handle);
  free_flight.run();
  check_equal(state.CallCount("ShipFreeFlight") - before, 2u,
              "ShipFreeFlight records the calls");
}

void test_hull_series_scaling() {
  ScriptFunState state;
  state.equipment.hull_base_size = 500;
  srhd::game::config::HullSeriesDefinition series;
  series.system_name = "Scaled";
  series.allowed_owners = 0x1F;
  series.allowed_ship_types = 0x3FF;
  series.size_percent = 80;
  series.cost_percent = 150;
  series.slot_bonuses[7] = -2;
  series.slot_bonuses[2] = -1;
  series.probability_weight = 1;
  state.hull_series.series.push_back(series);
  const std::uint32_t star = state.AddStar(u"Sol", 10, 20);
  const std::uint32_t planet = state.AddPlanet(u"P");
  PlanetInfo* info = state.PlanetFor(planet);
  info->star = static_cast<std::int32_t>(star);
  info->owner = k_owner_human;
  info->race = 2;
  info->random_state = 1;
  Program buy = make_program("h = BuyTransport(planet, 0);", state);
  declare(buy, {"h", "planet"});
  buy.variables()["planet"] = Value::from_dword(planet);
  buy.run();
  const ShipInfo* ship = state.ShipFor(buy.variable("h").as_dword());
  check(ship != nullptr && ship->equipped_hull != 0,
        "the scaled transport has a hull");
  if (ship != nullptr && ship->equipped_hull != 0) {
    check_equal(state.ItemObjectFor(ship->equipped_hull)->weight, 400,
                "SizePercent scales the hull weight (500 * 0.8)");
    check_equal(ship->slot_counts[7], 3, "the series weapon bonus lowers the slots");
    check_equal(ship->slot_counts[2], 0,
                "the radar slot clamps to its minimum");
    check_equal(ship->slot_counts[0], 1, "the fuel slot keeps its default");
  }
}

void test_generate_equipment_shop() {
  ScriptFunState state;
  state.equipment.hull_base_size = 500;
  state.equipment.fuel_tanks_base_size = 40;
  state.equipment.engine_base_size = 40;
  state.equipment.radar_base_size = 30;
  state.equipment.scanner_base_size = 30;
  state.equipment.cargo_hook_base_size = 40;
  state.equipment.repair_robot_base_size = 40;
  state.equipment.def_generator_base_size = 40;
  const std::uint32_t star = state.AddStar(u"Sol", 10, 20);
  const std::uint32_t planet = state.AddPlanet(u"Shop");
  PlanetInfo* info = state.PlanetFor(planet);
  info->star = static_cast<std::int32_t>(star);
  info->owner = k_owner_human;
  info->race = 2;
  info->random_state = 424242;
  info->invention_levels.fill(3);
  state.generate_equipment_shop(*info);
  check(info->equipment_shop.size() >= 8 && info->equipment_shop.size() <= 20,
        "the shop holds eight kinds within their count ranges");
  bool items_ok = true;
  for (const std::uint32_t handle : info->equipment_shop) {
    const ScriptItemObject* item = state.ItemObjectFor(handle);
    if (item == nullptr || item->cost <= 0 || item->weight < 1 ||
        item->level < 1 || item->level > 3 ||
        (item->cls != ScriptItemClass::kHull &&
         item->cls != ScriptItemClass::kEquipment)) {
      items_ok = false;
    }
  }
  check(items_ok, "every shop item is priced, sized and levelled");

  const std::uint32_t empty_planet = state.AddPlanet(u"Empty");
  PlanetInfo* empty = state.PlanetFor(empty_planet);
  empty->owner = k_owner_uninhabited;
  empty->random_state = 1;
  state.generate_equipment_shop(*empty);
  check(empty->equipment_shop.empty(), "an uninhabited planet has no shop");
}

void test_buy_equipment_at_planet() {
  ScriptFunState state;
  state.equipment.hull_base_size = 500;
  state.equipment.fuel_tanks_base_size = 40;
  state.equipment.engine_base_size = 40;
  state.equipment.radar_base_size = 30;
  state.equipment.scanner_base_size = 30;
  state.equipment.cargo_hook_base_size = 40;
  state.equipment.repair_robot_base_size = 40;
  state.equipment.def_generator_base_size = 40;
  const std::uint32_t star = state.AddStar(u"Sol", 10, 20);
  const std::uint32_t planet = state.AddPlanet(u"Shop");
  PlanetInfo* info = state.PlanetFor(planet);
  info->star = static_cast<std::int32_t>(star);
  info->owner = k_owner_human;
  info->race = 2;
  info->random_state = 424242;
  info->invention_levels.fill(3);
  state.generate_equipment_shop(*info);
  const std::size_t shop_before = info->equipment_shop.size();
  const std::uint32_t ship_handle = state.AddShip(u"Buyer");
  ShipInfo* ship = state.ShipFor(ship_handle);
  ship->money = 1000000;
  const int bought = state.buy_equipment_at_planet(*ship, *info);
  check(bought >= 1, "the buyer takes at least one item");
  check_equal(ship->inventory.size(), static_cast<std::size_t>(bought),
              "bought items land in the inventory");
  check(ship->money < 1000000, "the buyer pays for the items");
  check_equal(info->equipment_shop.size(), shop_before - bought,
              "bought items leave the shop");
  bool slots_ok = true;
  bool used_slot[11] = {};
  for (const std::uint32_t handle : ship->inventory) {
    const ScriptItemObject* item = state.ItemObjectFor(handle);
    if (item == nullptr || !item->equipped_flag || item->assigned_slot < 0 ||
        item->assigned_slot > 10 || used_slot[item->assigned_slot]) {
      slots_ok = false;
    } else {
      used_slot[item->assigned_slot] = true;
    }
  }
  check(slots_ok, "each bought item takes one distinct slot");

  const std::uint32_t poor_handle = state.AddShip(u"Poor");
  ShipInfo* poor = state.ShipFor(poor_handle);
  poor->money = 0;
  const int poor_bought = state.buy_equipment_at_planet(*poor, *info);
  check_equal(poor_bought, 0, "a buyer without money takes nothing");
}

void test_buy_replacement() {
  ScriptFunState state;
  const std::uint32_t star = state.AddStar(u"Sol", 10, 20);
  const std::uint32_t planet = state.AddPlanet(u"Shop");
  PlanetInfo* info = state.PlanetFor(planet);
  info->star = static_cast<std::int32_t>(star);
  info->owner = k_owner_human;
  info->race = 2;
  const std::uint32_t offer =
      state.AddItemObject(ScriptItemClass::kEquipment, k_item_type_engine);
  state.ItemObjectFor(offer)->weight = 80;
  state.ItemObjectFor(offer)->level = 2;
  state.ItemObjectFor(offer)->cost = 1000;
  info->equipment_shop.push_back(offer);

  const std::uint32_t ship_handle = state.AddShip(u"Upgrader");
  ShipInfo* ship = state.ShipFor(ship_handle);
  ship->money = 2000;
  const std::uint32_t owned =
      state.AddItemObject(ScriptItemClass::kEquipment, k_item_type_engine);
  state.ItemObjectFor(owned)->weight = 80;
  state.ItemObjectFor(owned)->level = 1;
  state.ItemObjectFor(owned)->cost = 100;
  state.ItemObjectFor(owned)->equipped_flag = true;
  state.ItemObjectFor(owned)->assigned_slot = 1;
  ship->inventory.push_back(owned);

  const int bought = state.buy_equipment_at_planet(*ship, *info);
  check_equal(bought, 1, "the buyer replaces the engine with the better offer");
  check_equal(ship->money, 1050,
              "the replacement resells the old engine at half price");
  check_equal(ship->inventory.size(), 1u, "the old engine leaves the inventory");
  const ScriptItemObject* replaced = state.ItemObjectFor(ship->inventory[0]);
  check(replaced != nullptr && replaced->cost == 1000 && replaced->assigned_slot == 1,
        "the new engine is equipped");
  check(state.ItemObjectFor(owned)->freed, "the old engine is freed");
  // A cheaper offer with a stronger stat still replaces the current item.
  ScriptFunState stat_state;
  const std::uint32_t star2 = stat_state.AddStar(u"Sol", 10, 20);
  const std::uint32_t planet2 = stat_state.AddPlanet(u"Shop");
  PlanetInfo* info2 = stat_state.PlanetFor(planet2);
  info2->star = static_cast<std::int32_t>(star2);
  info2->owner = k_owner_human;
  info2->race = 2;
  const std::uint32_t better =
      stat_state.AddItemObject(ScriptItemClass::kEquipment, k_item_type_engine);
  stat_state.ItemObjectFor(better)->weight = 80;
  stat_state.ItemObjectFor(better)->cost = 500;
  stat_state.ItemObjectFor(better)->engine_speed = 300;
  info2->equipment_shop.push_back(better);
  const std::uint32_t stat_ship_handle = stat_state.AddShip(u"Upgrader2");
  ShipInfo* stat_ship = stat_state.ShipFor(stat_ship_handle);
  stat_ship->money = 100;
  const std::uint32_t slower =
      stat_state.AddItemObject(ScriptItemClass::kEquipment, k_item_type_engine);
  stat_state.ItemObjectFor(slower)->weight = 80;
  stat_state.ItemObjectFor(slower)->cost = 1000;
  stat_state.ItemObjectFor(slower)->engine_speed = 200;
  stat_state.ItemObjectFor(slower)->equipped_flag = true;
  stat_state.ItemObjectFor(slower)->assigned_slot = 1;
  stat_ship->inventory.push_back(slower);
  const int stat_bought = stat_state.buy_equipment_at_planet(*stat_ship, *info2);
  check_equal(stat_bought, 1, "a stronger stat replaces a dearer item");
  check_equal(stat_ship->money, 100,
              "the stronger-but-cheaper engine leaves money unchanged");
  check_equal(stat_state.ItemObjectFor(stat_ship->inventory[0])->engine_speed,
              300, "the stronger engine is equipped");
}

void test_buy_one_offer() {
  ScriptFunState state;
  const std::uint32_t star = state.AddStar(u"Sol", 10, 20);
  const std::uint32_t planet = state.AddPlanet(u"Shop");
  PlanetInfo* info = state.PlanetFor(planet);
  info->star = static_cast<std::int32_t>(star);
  info->owner = k_owner_human;
  info->race = 2;
  const std::uint32_t offer =
      state.AddItemObject(ScriptItemClass::kEquipment, k_item_type_engine);
  state.ItemObjectFor(offer)->weight = 80;
  state.ItemObjectFor(offer)->cost = 100;
  info->equipment_shop.push_back(offer);
  const std::uint32_t ship_handle = state.AddShip(u"Buyer");
  ShipInfo* ship = state.ShipFor(ship_handle);
  ship->money = 1000;
  check(state.buy_one_offer(*ship, *info, offer), "the offer is bought");
  check_equal(ship->money, 900, "the cost is deducted");
  check_equal(ship->inventory.size(), 1u, "the item enters the inventory");
  check(info->equipment_shop.empty(), "the offer leaves the shop");
  check(!state.buy_one_offer(*ship, *info, offer),
        "a missing offer cannot be bought again");

  const std::uint32_t second_planet = state.AddPlanet(u"Shop2");
  PlanetInfo* info2 = state.PlanetFor(second_planet);
  info2->owner = k_owner_human;
  const std::uint32_t pricey =
      state.AddItemObject(ScriptItemClass::kEquipment, k_item_type_engine);
  state.ItemObjectFor(pricey)->cost = 5000;
  info2->equipment_shop.push_back(pricey);
  ShipInfo* poor = state.ShipFor(state.AddShip(u"Poor"));
  poor->money = 10;
  check(!state.buy_one_offer(*poor, *info2, pricey),
        "an unaffordable offer is refused");
}

void test_capital_ship_and_difficulty() {
  ScriptFunState state;
  const std::uint32_t ship = state.AddShip(u"Carrier");
  ShipInfo* info = state.ShipFor(ship);
  const std::uint32_t hull = state.AddItemObject(ScriptItemClass::kHull,
                                                 k_item_type_hull);
  info->equipped_hull = hull;

  Program program = make_program(
      "vCapital = CapitalShipStats(ShipHull);\n"
      "CapitalShipStats(ShipHull, 1);\n"
      "vSet = CapitalShipStats(ShipHull);\n",
      state);
  declare(program, {"vCapital", "vSet", "ShipHull"});
  program.variables()["ShipHull"] = Value::from_dword(hull);
  program.run();

  check_equal(program.variable("vCapital").as_int(), 0,
              "CapitalShipStats reports the default civilian hull");
  check_equal(program.variable("vSet").as_int(), 1,
              "CapitalShipStats writes the capital ship flag");
  check(state.ItemObjectFor(hull)->interceptors_enabled,
        "the capital ship enables interceptors");
  check_equal(state.ItemObjectFor(hull)->energy_max, 1000,
              "the missing energy argument defaults to 1000");
  check_equal(state.ItemObjectFor(hull)->energy, 0,
              "the energy stays at the new ceiling's floor");

  Program levels = make_program(
      "vDefault = GalaxyDiffLevels();\n"
      "vOne = GalaxyDiffLevels(0);\n"
      "vNine = GalaxyDiffLevels(9);\n"
      "vWrap = GalaxyDiffLevels(-1);\n",
      state);
  declare(levels, {"vDefault", "vOne", "vNine", "vWrap"});
  levels.run();
  // The mean of eight level-1 entries is (1+1)*50 = 100 per entry.
  check_equal(levels.variable("vDefault").as_int(), 100,
              "GalaxyDiffLevels averages the eight default entries");
  check_equal(levels.variable("vOne").as_int(), 100,
              "GalaxyDiffLevels(index) reports (level + 1) * 50");
  // Index 9 wraps to 1 (TGalaxyDifficultyIndex masks to 0..7).
  check_equal(levels.variable("vNine").as_int(), 100,
              "GalaxyDiffLevels masks the index to 0..7");
  check_equal(levels.variable("vWrap").as_int(), 100,
              "GalaxyDiffLevels wraps a negative index");
  check_equal(state.CallCount("CapitalShipStats"), 3,
              "the capital ship queries are recorded");

  // A raised level moves both answers; a zero level clears the hull again.
  ScriptFunState tuned;
  tuned.difficulty_levels = {0, 1, 2, 3, 4, 5, 6, 7};
  Program tuned_program = make_program(
      "vLow = GalaxyDiffLevels(0);\n"
      "vHigh = GalaxyDiffLevels(7);\n"
      "vMean = GalaxyDiffLevels();\n",
      tuned);
  declare(tuned_program, {"vLow", "vHigh", "vMean"});
  tuned_program.run();
  check_equal(tuned_program.variable("vLow").as_int(), 50,
              "the zero level answers 50");
  check_equal(tuned_program.variable("vHigh").as_int(), 400,
              "the top level answers 400");
  check_equal(tuned_program.variable("vMean").as_int(), 225,
              "the mean answers Round(total * 0.125)");

  // Capital ship 0 clears interceptors and zeroes the energy pair.
  ScriptFunState clear;
  const std::uint32_t clear_hull = clear.AddItemObject(
      ScriptItemClass::kHull, k_item_type_hull);
  ScriptItemObject& clear_item = *clear.ItemObjectFor(clear_hull);
  clear_item.capital_ship = 1;
  clear_item.interceptors_enabled = true;
  clear_item.energy = 400;
  clear_item.energy_max = 1000;
  Program clear_program = make_program(
      "vCapital = CapitalShipStats(ShipHull);\n"
      "CapitalShipStats(ShipHull, 1, 500);\n"
      "vClamped = CapitalShipStats(ShipHull);\n",
      clear);
  declare(clear_program, {"vCapital", "vClamped", "ShipHull"});
  clear_program.variables()["ShipHull"] = Value::from_dword(clear_hull);
  clear_program.run();
  check_equal(clear_program.variable("vCapital").as_int(), 1,
              "the stored capital ship flag answers first");
  check_equal(clear_item.energy_max, 500,
              "the explicit energy ceiling is stored");
  check_equal(clear_item.energy, 400,
              "the stored energy clamps to the new ceiling");
  check_equal(clear_program.variable("vClamped").as_int(), 1,
              "the setter answers the previous value");

  // Capital ship 0 clears interceptors and zeroes the energy pair.
  Program defeat_program = make_program(
      "CapitalShipStats(ShipHull, 0);\n"
      "vAfter = CapitalShipStats(ShipHull);\n",
      clear);
  declare(defeat_program, {"vAfter", "ShipHull"});
  defeat_program.variables()["ShipHull"] = Value::from_dword(clear_hull);
  defeat_program.run();
  check_equal(defeat_program.variable("vAfter").as_int(), 0,
              "a zero capital ship clears the flag");
  check(!clear_item.interceptors_enabled,
        "a zero capital ship disables interceptors");
  check_equal(clear_item.energy_max, 0,
              "a zero capital ship zeroes the energy ceiling");
  check_equal(clear_item.energy, 0,
              "a zero capital ship zeroes the energy");
}

int main() {
  test_ship_and_group_builtins();
  test_ship_errors();
  test_ship_destroy_and_join();
  test_transfer_ship();
  test_format();
  test_dialog_builtins();
  test_dialog_arity_errors();
  test_tips_turn_and_sound();
  test_ether_builtins();
  test_galaxy_events();
  test_stubbed_builtins();
  test_ship_state_builtins();
  test_ship_state_builtins_errors();
  test_goods_builtins();
  test_goods_builtins_errors();
  test_goods_ruins_for_buy();
  test_decay_and_surge_goods();
  test_no_target_to_ship();
  test_ruins_builtins();
  test_ct_and_count_in();
  test_ms_begin_init();
  test_ms_begin_turn_tips();
  test_ms_begin_turn_go_sb();
  test_ms_begin_turn_goods_and_ruins();
  test_ms_begin_dialogs();
  test_ms_begin_messages();
  test_ms_begin_states();
  test_ms_begin_states_no_target();
  test_ms_pb();
  test_program_and_hyperspace_builtins();
  test_partner_relation_and_lock_builtins();
  test_galaxy_lookup_builtins();
  test_galaxy_accessor_builtins();
  test_galaxy_accessor_errors();
  test_galaxy_builtins_errors();
  test_mission_flag_builtins();
  test_object_model_builtins();
  test_item_builtins();
  test_ship_containers();
  test_ship_refit();
  test_buy_ship_builtins();
  test_hull_series_scaling();
  test_buy_ranger();
  test_generate_equipment_shop();
  test_buy_equipment_at_planet();
  test_buy_replacement();
  test_buy_one_offer();
  test_advance_turn();
  test_takeoff_and_enter_star();
  test_can_jump_and_free_flight();
  test_planet_shop_storage();
  test_item_state_builtins();
  test_micro_module_builtins();
  test_micro_module_text_builtins();
  test_equipment_special_builtins();
  test_ship_improve_items();
  test_ship_improve_items_zero_count();
  test_star_neighbourhood();
  test_ship_service();
  test_ship_orders();
  test_skills_status_stats();
  test_pirate_status_and_tags();
  test_galaxy_planet_queries();
  test_space_distances();
  test_rank_and_pirate_status();
  test_holes();
  test_planet_advancement();
  test_star_transit_list();
  test_constellations();
  test_truce();
  test_talk_wealth_partners();
  test_game_date();
  test_text_quest_and_state();
  test_quest_locations();
  test_hull_fragility();
  test_achievements_and_misc();
  test_special_ships_and_kills();
  test_base_nodes_and_pirate_partners();
  test_queues_and_media();
  test_scope_constants();
  test_host_and_shared_variables();
  test_ship_star_planet_getters();
  test_equipment_and_player_getters();
  test_scope_coverage();
  test_ship_orders_advance();
  test_array_builtins();
  test_capital_ship_and_difficulty();

  if (failures != 0) {
    std::fprintf(stderr, "script_fun_tests: %d failure(s)\n", failures);
    return 1;
  }
  std::printf("script_fun_tests: OK\n");
  return 0;
}
