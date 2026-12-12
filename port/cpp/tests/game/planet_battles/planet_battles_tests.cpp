// D10c: the planetary battle data domain - the RobotsMap definitions, the
// completion data file and the MarkRobotsMapAsUsed history.

#include "srhd/game/planet_battles/planet_battles.hpp"
#include "srhd/game/script_fun/script_fun.hpp"
#include "srhd/script/program.hpp"
#include "srhd/script/error.hpp"

#include <cstdio>
#include <string>
#include <vector>

namespace {

using srhd::game::planet_battles::load_completion_data;
using srhd::game::planet_battles::load_robot_maps;
using srhd::game::planet_battles::record_completion;
using srhd::game::planet_battles::RobotMap;
using srhd::game::planet_battles::save_completion_data;
using srhd::game::script_fun::ScriptFunState;
using srhd::script::Program;
using srhd::script::Value;

int failures = 0;

Program make_program(const std::string& source, ScriptFunState& state) {
  return Program(source, srhd::game::script_fun::make_script_fun_builtins(state));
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

srhd::resources::ConfigTree make_language_config() {
  srhd::resources::ConfigTree language;
  language.parse_text(
      R"(RobotsMap {
        Map1 {
          Name = Test map
          Map = PB/robo1.pbm
          Access = 1
          Length = 40
          PlanetRace = People
          PlayerStatus = Any
          MinWins = 3
          MaxWins = 7
          Reiteration = 2
          Terron = Yes
          GovTextStart = line1
          GovTextStart = line2
        }
        Map2 {
          Name = Second
          Map = PB/robo2.pbm
          Access = 2
        }
      }
)");
  return language;
}

void test_load_robot_maps() {
  const auto language = make_language_config();
  const std::vector<RobotMap> maps = load_robot_maps(language);
  check_equal(static_cast<std::int64_t>(maps.size()), 2,
              "both RobotsMap blocks load");
  check_equal(maps[0].id, 1, "the id comes from the block name digits");
  check(maps[0].name == u"Test map", "the name field loads");
  check(maps[0].map == u"PB/robo1.pbm", "the map field loads");
  check_equal(maps[0].access, 1, "the access field loads");
  check_equal(maps[0].length, 40, "the length field loads");
  check(maps[0].planet_race == (1u << 2), "People joins the race mask");
  check_equal(maps[0].min_wins, 3, "MinWins loads");
  check_equal(maps[0].max_wins, 7, "MaxWins loads");
  check_equal(maps[0].reiteration, 2, "Reiteration loads");
  check(maps[0].terron, "Terron Yes parses as enabled");
  check(maps[0].gov_text_start == u"line1\r\nline2",
        "the repeated GovTextStart params join with CRLF");
  check_equal(maps[1].group, -1, "an absent Group answers -1");
  check(!maps[1].terron, "an absent Terron parses as disabled");
}

void test_completion_roundtrip() {
  std::vector<std::int32_t> completion;
  record_completion(completion, 3, -95, 2);
  check_equal(static_cast<std::int64_t>(completion.size()), 8,
              "recording map 3 grows the list to eight slots");
  check_equal(completion[6], -95, "the score lands in the score slot");
  check_equal(completion[7], 2, "the level lands in the level slot");

  // A worse level is ignored; a better score at the same level shrinks.
  record_completion(completion, 3, -120, 1);
  check_equal(completion[7], 2, "a lower level does not overwrite");
  record_completion(completion, 3, -150, 2);
  check_equal(completion[6], -150,
              "a better (more negative) score replaces at the same level");

  const auto bytes = save_completion_data(completion);
  const auto loaded = load_completion_data(bytes);
  check(loaded == completion, "the completion data round-trips");

  // A corrupted payload loads as empty, like the original's Abort.
  auto broken = bytes;
  broken[broken.size() - 1] ^= 0xFF;
  check(load_completion_data(broken).empty(),
        "a crc mismatch loads as no data");
}

void test_mark_robots_map_as_used() {
  ScriptFunState state;
  state.current_turn = 17;
  const auto language = make_language_config();
  state.robot_maps.reserve(2);
  for (RobotMap map : load_robot_maps(language)) {
    state.robot_maps.push_back({});
    srhd::game::script_fun::ScriptFunState::RobotMap& stored =
        state.robot_maps.back();
    stored.id = map.id;
    stored.name = map.name;
    stored.map = map.map;
    stored.access = map.access;
  }

  Program program = make_program(
      "MarkRobotsMapAsUsed('PB/robo1.pbm');\n"
      "MarkRobotsMapAsUsed('PB/robo2.pbm', 1);\n",
      state);
  program.run();
  check_equal(static_cast<std::int64_t>(state.planet_battle_history.size()), 2,
              "both matched maps join the history");
  check_equal(state.planet_battle_history[0].map_id, 1,
              "the history entry carries the map id");
  check_equal(state.planet_battle_history[0].result_code, 1,
              "the fresh entry answers result code 1");
  check_equal(state.planet_battle_history[0].date_turn, 17,
              "the entry is stamped with the current turn");
  check_equal(state.last_planet_battle_turn, 17,
              "the nonzero flag stamps LastPlanetBattleTurn");

  Program unknown = make_program("MarkRobotsMapAsUsed('PB/none.pbm');\n", state);
  bool threw = false;
  try {
    unknown.run();
  } catch (const std::exception&) {
    threw = true;
  }
  check(threw, "an unknown map name raises like the original");
}

} // namespace

int main() {
  test_load_robot_maps();
  test_completion_roundtrip();
  test_mark_robots_map_as_used();
  if (failures == 0) {
    std::printf("planet_battles_tests: OK\n");
    return 0;
  }
  std::fprintf(stderr, "planet_battles_tests: %d failure(s)\n", failures);
  return 1;
}
