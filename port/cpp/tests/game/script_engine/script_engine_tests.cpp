// D8b: the script engine - the turn code of the galaxy scripts, the scope
// that survives between the turns and the removal of the finished scripts.

#include "srhd/game/runtime/galaxy_runtime.hpp"
#include "srhd/game/script/scr.hpp"
#include "srhd/game/script_engine/script_engine.hpp"
#include "srhd/game/script_fun/script_state_save.hpp"
#include "srhd/game/script_fun/script_fun.hpp"
#include "srhd/script/program.hpp"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace {

using srhd::game::runtime::GalaxyRuntime;
using srhd::game::script::ScriptDefinition;
using srhd::game::script::ScriptVariable;
using srhd::game::script::ScriptVariableKind;
using srhd::game::script_engine::ActiveScript;
using srhd::game::script_engine::ScriptEngine;
using srhd::game::script_fun::ScriptFunState;
using srhd::script::Program;
using srhd::script::Value;

int failures = 0;

// A minimal program over the script-fun builtins, the way the script engine
// runs its containers.
Program make_program(const std::string& source, ScriptFunState& state) {
  return Program(source, srhd::game::script_fun::make_script_fun_builtins(state));
}

void declare(Program& program,
             const std::vector<std::string>& names) {
  for (const std::string& name : names) {
    if (!program.has_variable(name)) {
      program.variables()[name] = Value();
    }
  }
}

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

void check_text(const std::u16string& actual, const std::u16string& expected,
                const std::string& description) {
  if (actual != expected) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", description.c_str());
  }
}

// A container with a turn code that counts its own turns and a local variable
// the scope of the script keeps.
ScriptDefinition make_definition(const std::u16string& turn_code,
                                 const std::u16string& counter_name) {
  ScriptDefinition definition;
  definition.version = 6;
  ScriptVariable counter;
  counter.name = counter_name;
  counter.kind = ScriptVariableKind::kInt;
  counter.int_value = 0;
  definition.local_variables.push_back(counter);
  definition.turn_code = turn_code;
  return definition;
}

// A container whose turn code counts a variable of the shared scope.
ScriptDefinition make_shared_definition() {
  ScriptDefinition definition;
  definition.version = 6;
  ScriptVariable counter;
  counter.name = u"counter";
  counter.kind = ScriptVariableKind::kInt;
  counter.int_value = 0;
  definition.local_variables.push_back(counter);
  ScriptVariable shared;
  shared.name = u"shared";
  shared.kind = ScriptVariableKind::kInt;
  shared.int_value = 0;
  definition.shared_variables.push_back(shared);
  definition.turn_code = u"shared = shared + 1;\n";
  return definition;
}

void test_turn_code_runs() {
  ScriptEngine engine;
  const std::size_t index = engine.start_script(
      make_definition(u"counter = counter + 1;\n", u"counter"), u"Test.scr");
  check_equal(static_cast<std::int64_t>(index), 0,
              "the first script takes the index zero");
  check_equal(static_cast<std::int64_t>(engine.scripts().size()), 1,
              "the engine holds one script");

  // A script without ships is dropped at the end of the turn, so the test
  // binds one first.
  engine.scripts()[index].ships.push_back(1);
  const std::size_t executed = engine.run_turn_codes();
  check_equal(static_cast<std::int64_t>(executed), 1,
              "the turn code of the script ran");
  check_equal(static_cast<std::int64_t>(engine.scripts().size()), 1,
              "the script stays while it has ships");
  check_equal(engine.scripts()[index].locals.at("counter").as_int(), 1,
              "the turn code changed the scope of the script");

  engine.run_turn_codes();
  check_equal(engine.scripts()[index].locals.at("counter").as_int(), 2,
              "the scope survives the next turn");
}

void test_init_code_runs_once() {
  ScriptEngine engine;
  ScriptDefinition definition = make_definition(
      u"counter = counter + 1;\n", u"counter");
  definition.init_code = u"counter = counter + 10;\n";
  const std::size_t index = engine.start_script(std::move(definition),
                                                u"Init.scr");
  check_equal(engine.scripts()[index].locals.at("counter").as_int(), 10,
              "the init code runs when the script starts");
  engine.scripts()[index].ships.push_back(1);
  engine.run_turn_codes();
  check_equal(engine.scripts()[index].locals.at("counter").as_int(), 11,
              "the init code runs once before the turn code");
}

void test_finished_scripts_are_removed() {
  ScriptEngine engine;
  const std::size_t index =
      engine.start_script(make_definition(u"", u"counter"), u"Empty.scr");
  engine.scripts()[index].ships.push_back(7);
  check_equal(static_cast<std::int64_t>(engine.scripts().size()), 1,
              "the script is in the list");
  const std::size_t removed = engine.remove_finished_scripts();
  check_equal(static_cast<std::int64_t>(removed), 0,
              "a script with ships stays");
  engine.scripts()[index].ships.clear();
  check_equal(static_cast<std::int64_t>(engine.remove_finished_scripts()), 1,
              "a script without ships is dropped");
  check_equal(static_cast<std::int64_t>(engine.scripts().size()), 0,
              "the list is empty after the drop");
}

void test_shared_scope_is_common() {
  ScriptEngine engine;
  const std::size_t first = engine.start_script(make_shared_definition(),
                                                 u"First.scr");
  const std::size_t second = engine.start_script(make_shared_definition(),
                                                  u"Second.scr");
  engine.scripts()[first].ships.push_back(1);
  engine.scripts()[second].ships.push_back(2);
  engine.run_turn_codes();
  // The shared scope belongs to the galaxy, not to a script.
  check_equal(engine.state().shared_variables["shared"].as_int(), 2,
              "both scripts wrote to the shared scope");
  check_equal(engine.scripts()[first].locals.at("counter").as_int(), 0,
              "the local scope of the first script is its own");
}

void test_find_script() {
  ScriptEngine engine;
  engine.start_script(make_definition(u"", u"counter"), u"Alpha.scr");
  engine.start_script(make_definition(u"", u"counter"), u"Beta.scr");
  check_equal(engine.find_script(u"Beta.scr"), 2,
              "the script is found by its file name");
  check_equal(engine.find_script(u"Gamma.scr"), 0,
              "an unknown file name answers zero");
}

void test_runtime_runs_the_scripts() {
  GalaxyRuntime runtime;
  runtime.galaxy.current_turn = 5;
  const std::size_t index = runtime.scripts.start_script(
      make_definition(u"counter = counter + 1;\n", u"counter"), u"Turn.scr");
  runtime.scripts.scripts()[index].ships.push_back(1);
  runtime.run_turn();
  check_equal(runtime.scripts.scripts()[index].locals.at("counter").as_int(), 1,
              "the turn cycle ran the turn code of the script");
  check_equal(runtime.scripts.state().turn,
              static_cast<std::int64_t>(runtime.galaxy.current_turn),
              "the script state knows the turn");
}

// The scripts close the day they run on: the turn code sees the number of the
// day before the increment (aGalaxy.pas:2316-2348), and a script that writes
// the turn moves the canonical counter of the galaxy.
void test_scripts_see_the_turn_before_the_increment() {
  GalaxyRuntime runtime;
  runtime.galaxy.current_turn = 7;
  ScriptDefinition definition;
  definition.version = 6;
  ScriptVariable seen;
  seen.name = u"seen";
  seen.kind = ScriptVariableKind::kInt;
  seen.int_value = -1;
  definition.local_variables.push_back(seen);
  definition.turn_code = u"seen = CurTurn();\n";
  const std::size_t index =
      runtime.scripts.start_script(std::move(definition), u"Clock.scr");
  runtime.scripts.scripts()[index].ships.push_back(1);

  runtime.run_turn();
  check_equal(runtime.scripts.scripts()[index].locals.at("seen").as_int(), 7,
              "the turn code saw the turn before the increment");
  check_equal(runtime.galaxy.current_turn, 8,
              "the counter grew by one after the scripts");
  check_equal(runtime.scripts.state().turn, 8,
              "the script state follows the canonical counter");

  // The second day sees the number of the second day.
  runtime.run_turn();
  check_equal(runtime.scripts.scripts()[index].locals.at("seen").as_int(), 8,
              "the next turn code saw the grown counter");
  check_equal(runtime.galaxy.current_turn, 9,
              "the counter grew again by one");
}

// A script that writes the turn writes the clock of the galaxy: there is no
// second counter next to GalaxyState::current_turn.
void test_script_writes_the_canonical_turn() {
  GalaxyRuntime runtime;
  runtime.galaxy.current_turn = 3;
  ScriptDefinition definition;
  definition.version = 6;
  ScriptVariable seen;
  seen.name = u"seen";
  seen.kind = ScriptVariableKind::kInt;
  seen.int_value = -1;
  definition.local_variables.push_back(seen);
  definition.turn_code = u"CurTurn(100);\nseen = CurTurn();\n";
  const std::size_t index =
      runtime.scripts.start_script(std::move(definition), u"Write.scr");
  runtime.scripts.scripts()[index].ships.push_back(1);

  runtime.run_turn();
  check_equal(runtime.scripts.scripts()[index].locals.at("seen").as_int(), 100,
              "the script reads the turn it wrote");
  check_equal(runtime.galaxy.current_turn, 101,
              "the written turn moved the canonical counter");
  check_equal(runtime.turn_state.current_turn, 101,
              "the turn state follows the canonical counter");
  check_equal(runtime.scripts.state().turn, 101,
              "the script state follows the canonical counter");
}

// The world step of the script galaxy does not count the day on its own when
// the runtime owns the clock.
void test_owned_state_does_not_count_the_day() {
  GalaxyRuntime runtime;
  runtime.galaxy.current_turn = 4;
  runtime.sync_script_clock();
  const std::uint32_t star = runtime.scripts.state().AddStar(u"Dest", 10, 0);
  (void)star;
  const std::uint32_t ship_handle = runtime.scripts.state().AddShip(u"Mover");
  ScriptFunState& state = runtime.scripts.state();
  srhd::game::script_fun::ShipInfo* ship = state.ShipFor(ship_handle);
  ship->speed = 1;
  ship->order = srhd::game::script_fun::k_order_move;
  ship->order_destination_x = 10.0f;
  ship->order_destination_y = 0.0f;

  state.advance_turn();
  check_equal(ship->x, 1, "the world step still moves the ordered ship");
  check_equal(state.turn, 4,
              "an owned state leaves the counter to its owner");

  ScriptFunState standalone;
  standalone.AddShip(u"Solo");
  standalone.advance_turn();
  check_equal(standalone.turn, 1,
              "a standalone state still counts the day itself");
  check_equal(standalone.current_turn, 1,
              "a standalone state mirrors the counter into CurrentTurn");
}

void test_mission_turn_code_runs() {
  const auto fixture = std::filesystem::path(__FILE__).parent_path() /
                       "../script/scr/fixtures/MS_Begin.scr";
  std::ifstream input(fixture, std::ios::binary);
  check(static_cast<bool>(input), "MS_Begin.scr fixture opens");
  if (!input) {
    return;
  }
  std::vector<std::uint8_t> bytes(std::istreambuf_iterator<char>(input), {});
  const auto definition = srhd::game::script::LoadScriptDefinition(
      std::move(bytes));
  ScriptEngine engine;
  const std::size_t index = engine.start_script(definition, u"MS_Begin.scr");
  check(!engine.scripts()[index].ships.empty(),
        "MS_Begin binds its group ships");
  check_equal(static_cast<std::int64_t>(engine.run_turn_codes()), 1,
              "the turn engine executes MS_Begin.scr without a script error");
  check_equal(engine.state().current_ship, 0,
              "the current ship is cleared after the turn code");
}

void test_engine_save_load() {
  ScriptEngine engine;
  ScriptDefinition definition = make_shared_definition();
  definition.init_code = u"counter = counter + 10;\n";
  definition.turn_code = u"counter = counter + 1;\nshared = shared + 1;\n";
  engine.start_script(std::move(definition), u"Saved.scr");
  engine.scripts()[0].ships.push_back(1);
  engine.scripts()[0].ether_ids.push_back("bubble");
  engine.scripts()[0].template_index = 3;
  // D8d: the script-facing world travels with the engine.
  const std::uint32_t planet = engine.state().AddPlanet(u"Home");
  engine.state().PlanetFor(planet)->population = 4242;
  const std::uint32_t item = engine.state().AddItem(u"Crystal");
  engine.state().ItemFor(item)->can_sell = true;
  engine.run_turn_codes();
  check_equal(engine.scripts()[0].locals.at("counter").as_int(), 11,
              "the script counts before the save");

  const auto bytes = engine.save();
  ScriptEngine restored;
  restored.load(bytes);
  check_equal(static_cast<std::int64_t>(restored.scripts().size()), 1,
              "the save restores the script list");
  check_text(restored.scripts()[0].file_name, u"Saved.scr",
             "the save restores the file name");
  check_equal(restored.scripts()[0].locals.at("counter").as_int(), 11,
              "the save restores the local scope");
  check_equal(restored.state().shared_variables["shared"].as_int(), 1,
              "the save restores the shared scope");
  check_equal(static_cast<std::int64_t>(restored.scripts()[0].ether_ids.size()),
              1, "the save restores the ether ids");
  check_equal(restored.scripts()[0].template_index, 3,
              "the save restores the template index");
  // D8d: the script-facing world rides with the engine save.
  check_equal(static_cast<std::int64_t>(restored.state().planets.size()), 1,
              "the engine save restores the planets");
  check_equal(restored.state().PlanetFor(planet)->population, 4242,
              "the planet fields survive the engine save");
  check_equal(static_cast<std::int64_t>(restored.state().items.size()), 1,
              "the engine save restores the script items");
  check(restored.state().ItemFor(item)->can_sell,
        "the script item fields survive the engine save");

  // The restored script keeps running from the saved scope.
  restored.scripts()[0].ships.push_back(1);
  restored.run_turn_codes();  check_equal(restored.scripts()[0].locals.at("counter").as_int(), 12,
              "the restored script continues its turn code");
  check_equal(restored.state().shared_variables["shared"].as_int(), 2,
              "the restored script shares the galaxy scope");
}

void test_engine_load_rejects_garbage() {
  ScriptEngine engine;
  bool threw = false;
  try {
    engine.load({1, 2, 3});
  } catch (const std::exception&) {
    threw = true;
  }
  check(threw, "a truncated script blob is rejected");
}

void test_runtime_saves_scripts() {
  GalaxyRuntime runtime;
  runtime.galaxy.current_turn = 5;
  ScriptDefinition definition = make_shared_definition();
  definition.init_code = u"counter = counter + 10;\n";
  definition.turn_code = u"counter = counter + 1;\nshared = shared + 1;\n";
  runtime.scripts.start_script(std::move(definition), u"Cycle.scr");
  runtime.scripts.scripts()[0].ships.push_back(1);
  runtime.run_turn();
  const auto expected_hash = runtime.state_hash();
  const auto bytes = runtime.save();

  GalaxyRuntime restored;
  restored.load(bytes);
  check_equal(static_cast<std::int64_t>(restored.scripts.scripts().size()), 1,
              "the runtime save restores the scripts");
  check_equal(restored.scripts.scripts()[0].locals.at("counter").as_int(), 11,
              "the runtime save restores the script init and turn results");
  check_equal(static_cast<std::int64_t>(restored.state_hash()),
              static_cast<std::int64_t>(expected_hash),
              "the runtime hash survives the save and the load");
}

// D10b: RebuildEquipmentCache unequips items whose slot the hull lacks (the
// fuel/engine pair is never touched), and the chaotic rule changes the Rnd path.
void test_rebuild_cache_and_chaotic_rnd() {
  ScriptFunState state;
  const std::uint32_t player = state.AddShip(u"Ranger");
  state.player_ship = player;
  srhd::game::script_fun::ShipInfo* ship = state.ShipFor(player);
  ship->slot_counts[static_cast<std::size_t>(srhd::game::script_fun::k_slot_fuel_tanks)] = 1;
  ship->slot_counts[static_cast<std::size_t>(srhd::game::script_fun::k_slot_radar)] = 0;

  const std::uint32_t tank = state.AddItemObject(
      srhd::game::script_fun::ScriptItemClass::kEquipment,
      srhd::game::script_fun::k_item_type_fuel_tanks);
  const std::uint32_t radar = state.AddItemObject(
      srhd::game::script_fun::ScriptItemClass::kEquipment,
      srhd::game::script_fun::k_item_type_radar);
  state.ItemObjectFor(tank)->equipped_flag = true;
  state.ItemObjectFor(radar)->equipped_flag = true;
  ship->inventory = {tank, radar};

  state.rebuild_equipment_cache(*ship);
  check(state.ItemObjectFor(tank)->equipped_flag,
        "the fuel tank keeps its equipped flag");
  check(!state.ItemObjectFor(radar)->equipped_flag,
        "the radar is unequipped when the hull has no radar slot");

  // The chaotic rule changes the Rnd draw path; both paths stay in range.
  state.chaotic_random = true;
  Program chaotic = make_program("r = Rnd(10, 20);\n", state);
  declare(chaotic, {"r"});
  chaotic.run();
  const std::int64_t drawn = chaotic.variable("r").as_int();
  check(drawn >= 10 && drawn <= 20, "the chaotic Rnd draw stays in range");
  const std::int64_t seed_after = state.random_state;
  chaotic.run();
  check(state.random_state != seed_after,
        "the chaotic Rnd still advances the state");
}

void test_runtime_syncs_chaotic_rule() {
  GalaxyRuntime runtime;
  runtime.galaxy.current_turn = 2;
  runtime.galaxy.custom_rules.enabled = true;
  runtime.galaxy.custom_rules.chaotic_random = true;
  const std::size_t index = runtime.scripts.start_script(
      make_definition(u"counter = counter + 1;\n", u"counter"), u"Chaos.scr");
  runtime.scripts.scripts()[index].ships.push_back(1);
  runtime.run_turn();
  check(runtime.scripts.state().chaotic_random,
        "the runtime publishes the chaotic rule to the scripts");
  check_equal(runtime.scripts.scripts()[index].locals.at("counter").as_int(), 1,
              "the turn code ran under the chaotic rule");
}
// D8d: the script-facing world round-trips through its own blob.
void test_script_fun_state_roundtrip() {
  ScriptFunState state;
  state.current_turn = 33;
  state.player_ship = 1;
  const std::uint32_t ship = state.AddShip(u"Ranger");
  state.ShipFor(ship)->money = 4321;
  state.ShipFor(ship)->inventory.push_back(0);
  const std::uint32_t planet = state.AddPlanet(u"Home");
  state.PlanetFor(planet)->population = 900;
  const std::uint32_t star = state.AddStar(u"Sol", 10, 20);
  state.StarFor(star)->asteroids = {1, 2, 3};
  state.planet_news.push_back(u"news line");
  state.journal_records.push_back(u"journal line");
  state.shared_variables["shared"] = srhd::script::Value::from_int(7);

  const auto bytes = save_script_fun_state(state);
  ScriptFunState restored;
  load_script_fun_state(restored, bytes);
  check_equal(restored.current_turn, 33, "the state blob restores the turn");
  check_equal(static_cast<std::int64_t>(restored.ships.size()), 1,
              "the state blob restores the ships");
  check_equal(restored.ShipFor(ship)->money, 4321,
              "the ship fields survive");
  check_equal(static_cast<std::int64_t>(restored.planets.size()), 1,
              "the planets survive");
  check_equal(restored.PlanetFor(planet)->population, 900,
              "the planet fields survive");
  check_equal(static_cast<std::int64_t>(restored.stars.size()), 1,
              "the stars survive");
  check_equal(static_cast<std::int64_t>(restored.StarFor(star)->asteroids.size()),
              3, "the star asteroids survive");
  check_equal(static_cast<std::int64_t>(restored.planet_news.size()), 1,
              "the planet news survives");
  check_equal(static_cast<std::int64_t>(restored.journal_records.size()), 1,
              "the journal survives");
  check_equal(restored.shared_variables["shared"].as_int(), 7,
              "the state blob carries the shared scope");

  bool threw = false;
  try {
    ScriptFunState broken;
    load_script_fun_state(broken, {1, 2, 3});
  } catch (const std::exception&) {
    threw = true;
  }
  check(threw, "a truncated state blob is rejected");
}

} // namespace

int main() {
  test_turn_code_runs();
  test_init_code_runs_once();
  test_finished_scripts_are_removed();
  test_shared_scope_is_common();
  test_find_script();
  test_runtime_runs_the_scripts();
  test_scripts_see_the_turn_before_the_increment();
  test_script_writes_the_canonical_turn();
  test_owned_state_does_not_count_the_day();
  test_mission_turn_code_runs();
  test_engine_save_load();
  test_engine_load_rejects_garbage();
  test_runtime_saves_scripts();
  test_rebuild_cache_and_chaotic_rnd();
  test_runtime_syncs_chaotic_rule();
  test_script_fun_state_roundtrip();
  if (failures == 0) {
    std::printf("script_engine_tests: OK\n");
    return 0;
  }
  std::fprintf(stderr, "script_engine_tests: %d failure(s)\n", failures);
  return 1;
}
