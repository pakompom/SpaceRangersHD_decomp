#include "srhd/game/script/scr.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

namespace {

using srhd::game::script::LoadScriptDefinition;
using srhd::game::script::ScriptDefinition;
using srhd::game::script::ScriptVariableKind;
using srhd::game::script::ScrError;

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

std::vector<std::uint8_t> read_fixture(const std::string& name) {
  const auto path = std::filesystem::path(__FILE__).parent_path() /
                    "fixtures" / name;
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

std::size_t count_planets(const ScriptDefinition& definition) {
  std::size_t total = 0;
  for (const auto& star : definition.stars) total += star.planets.size();
  return total;
}

bool contains(const std::u16string& haystack, const std::u16string& needle) {
  return haystack.find(needle) != std::u16string::npos;
}

void test_ms_pb() {
  auto bytes = read_fixture("MS_PB.scr");
  if (bytes.empty()) return;

  ScriptDefinition definition;
  bool threw = false;
  try {
    definition = LoadScriptDefinition(bytes);
  } catch (const ScrError&) {
    threw = true;
  }
  check(!threw, "MS_PB.scr loads without error");
  if (threw) return;

  check_equal(definition.version, 6, "MS_PB.scr version is 6");

  // D58: the container carries the five declared locals plus the seven host
  // variables the original adds to every script scope (aScript.pas:3175-3181).
  check_equal(static_cast<std::int64_t>(definition.local_variables.size()), 12,
              "MS_PB.scr has 5 local and 7 host variables");
  if (definition.local_variables.size() == 12) {
    const std::u16string expected[5] = {
        u"info_cost", u"playerStar", u"playerPlanet", u"GroupNew", u"dPB"};
    for (int index = 0; index < 5; ++index) {
      check(definition.local_variables[index].name == expected[index],
            "MS_PB.scr local variable name #" + std::to_string(index));
    }
    check(definition.local_variables[0].kind == ScriptVariableKind::kInt ||
              definition.local_variables[0].kind == ScriptVariableKind::kDword,
            "info_cost has a numeric kind");
    const std::u16string hosts[7] = {
        u"EndState",     u"CurShip",       u"GABStatus",     u"GQuestStatus",
        u"GRobotStatus", u"GVideoStatus",  u"GAnswerData"};
    for (int index = 0; index < 7; ++index) {
      check(definition.local_variables[5 + index].name == hosts[index],
            "MS_PB.scr host variable name #" + std::to_string(index));
    }
  }
  // D58: the shared block of the container (GlobalScriptVariables).
  check_equal(static_cast<std::int64_t>(definition.shared_variables.size()), 1,
              "MS_PB.scr has 1 shared variable");

  // MS_PB declares no constellations; its single star references none
  // (constellation_index == -1).
  check_equal(static_cast<std::int64_t>(definition.constellations.size()), 0,
              "MS_PB.scr has 0 constellations");
  check(definition.stars.size() == 1 &&
            definition.stars[0].constellation_index == -1,
        "MS_PB.scr star playerStar has no constellation");

  check(!definition.stars.empty(), "MS_PB.scr stars are not empty");
  check(count_planets(definition) > 0, "MS_PB.scr planets are not empty");
  check(definition.places.empty(), "MS_PB.scr has no places");
  check(!definition.groups.empty(), "MS_PB.scr groups are not empty");
  check(definition.items.empty(), "MS_PB.scr has no items");

  check_equal(static_cast<std::int64_t>(definition.states.size()), 1,
              "MS_PB.scr has 1 state");
  check(definition.states.size() == 1 &&
            definition.states[0].name == u"StateNew" &&
            definition.states[0].state_kind == 0,
        "MS_PB.scr state is the idle StateNew");
  check_equal(static_cast<std::int64_t>(definition.dialogs.size()), 1,
              "MS_PB.scr has 1 dialog");
  check(definition.dialogs.size() == 1 &&
            definition.dialogs[0].name == u"dPB",
        "MS_PB.scr dialog is dPB");
  check_equal(static_cast<std::int64_t>(definition.dialog_messages.size()), 7,
              "MS_PB.scr has 7 dialog messages");
  check_equal(static_cast<std::int64_t>(definition.dialog_answers.size()), 7,
              "MS_PB.scr has 7 dialog answers");

  check(definition.init_code.empty(), "MS_PB.scr init code is empty");
  check(!definition.turn_code.empty(), "MS_PB.scr turn code is not empty");
  check(contains(definition.turn_code, u"MS_PB_DialogOk") &&
            contains(definition.turn_code, u"ShipOut"),
        "MS_PB.scr turn code mentions MS_PB_DialogOk and ShipOut");
  check(!definition.auxiliary_code.empty(),
        "MS_PB.scr auxiliary code is not empty");
  check(contains(definition.auxiliary_code, u"AddDialogOverride('dPB',150)"),
        "MS_PB.scr auxiliary code overrides dialog dPB");

  // Truncated buffer must fail.
  auto truncated = bytes;
  truncated.resize(truncated.size() / 2);
  bool truncated_threw = false;
  try {
    LoadScriptDefinition(truncated);
  } catch (const ScrError&) {
    truncated_threw = true;
  }
  check(truncated_threw, "MS_PB.scr truncated buffer raises ScrError");

  // Versions outside 5..8 must fail.
  for (std::uint32_t version : {std::uint32_t(4), std::uint32_t(9)}) {
    auto patched = bytes;
    patched[0] = static_cast<std::uint8_t>(version);
    bool version_threw = false;
    try {
      LoadScriptDefinition(patched);
    } catch (const ScrError&) {
      version_threw = true;
    }
    check(version_threw, "MS_PB.scr version " + std::to_string(version) +
                             " raises ScrError");
  }
}

void test_unterminated_variable_name() {
  // Version 6, payload at 6, one variable with an unterminated UTF-16 name.
  const std::vector<std::uint8_t> header = {6, 0, 0, 0, 6, 0, 1, 0, 0, 0};
  for (const std::size_t length : {0u, 1u, 2u, 3u, 4u}) {
    auto bytes = header;
    bytes.insert(bytes.end(), length, 0x41);
    bool threw = false;
    try {
      LoadScriptDefinition(std::move(bytes));
    } catch (const ScrError&) {
      threw = true;
    }
    check(threw, "unterminated variable name raises ScrError, length " +
                     std::to_string(length));
  }
}

void test_ms_begin() {
  auto bytes = read_fixture("MS_Begin.scr");
  if (bytes.empty()) return;

  ScriptDefinition definition;
  bool threw = false;
  try {
    definition = LoadScriptDefinition(bytes);
  } catch (const ScrError& error) {
    threw = true;
    std::fprintf(stderr, "FAIL: MS_Begin.scr raised %s\n", error.what());
  }
  check(!threw, "MS_Begin.scr loads without error");
  if (threw) return;

  check_equal(definition.version, 6, "MS_Begin.scr version is 6");
  check_equal(static_cast<std::int64_t>(definition.local_variables.size()), 55,
              "MS_Begin.scr has 48 local and 7 host variables");
  check_equal(static_cast<std::int64_t>(definition.shared_variables.size()), 2,
              "MS_Begin.scr has 2 shared variables");
  check_equal(static_cast<std::int64_t>(definition.constellations.size()), 0,
              "MS_Begin.scr has 0 constellations");
  check_equal(static_cast<std::int64_t>(definition.stars.size()), 2,
              "MS_Begin.scr has 2 stars");
  check_equal(static_cast<std::int64_t>(definition.places.size()), 10,
              "MS_Begin.scr has 10 places");
  check_equal(static_cast<std::int64_t>(definition.items.size()), 1,
              "MS_Begin.scr has 1 item");
  check_equal(static_cast<std::int64_t>(definition.groups.size()), 7,
              "MS_Begin.scr has 7 groups");
  check_equal(static_cast<std::int64_t>(definition.states.size()), 15,
              "MS_Begin.scr has 15 states");
  check_equal(static_cast<std::int64_t>(definition.dialogs.size()), 7,
              "MS_Begin.scr has 7 dialogs");
  check_equal(static_cast<std::int64_t>(definition.dialog_messages.size()), 29,
              "MS_Begin.scr has 29 dialog messages");
  check_equal(static_cast<std::int64_t>(definition.dialog_answers.size()), 29,
              "MS_Begin.scr has 29 dialog answers");

  check(!definition.init_code.empty(), "MS_Begin.scr init code is not empty");
  check(!definition.turn_code.empty(), "MS_Begin.scr turn code is not empty");
  // MS_Begin writes its auxiliary slot empty; the mission logic lives in the
  // init and turn code.
  check(definition.auxiliary_code.empty(),
        "MS_Begin.scr auxiliary code is empty");
}

} // namespace

int main() {
  test_ms_pb();
  test_unterminated_variable_name();
  test_ms_begin();

  if (failures != 0) {
    std::fprintf(stderr, "scr_tests: %d failure(s)\n", failures);
    return 1;
  }
  std::printf("scr_tests: OK\n");
  return 0;
}
