#include "srhd/game/robot/robot_map.hpp"

#include "srhd/resources/config_tree.hpp"

#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <string>

namespace {

using namespace srhd::game::robot;
using srhd::resources::ConfigTree;

int failures = 0;

void check(bool condition, const std::string& description) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", description.c_str());
  }
}

constexpr const char* kConfigText =
    "RobotsMap ~ {\n"
    "  Map12 {\n"
    "    Name = Alpha\n"
    "    Name = Beta\n"
    "    Map = alpha.cmap\n"
    "    Group = 0\n"
    "    Access = 1\n"
    "    Side = Red Blue\n"
    "    Length = 90\n"
    "    PlanetRace = People Fei\n"
    "    PlayerRace = Any\n"
    "    PlayerStatus = Trader Warrior\n"
    "    MinWins = -2\n"
    "    MaxWins = 5\n"
    "    Reiteration = map3\n"
    "    ReinforcementsDisabled = 1\n"
    "    Terron = TRUE\n"
    "    Demo = no\n"
    "    AfterLiberation = yes\n"
    "    GovTextStart = GStart\n"
    "    RobotsWin = RWin\n"
    "    FromAuthor = Author\n"
    "  }\n"
    "  Map7 {\n"
    "    Name = Gamma\n"
    "    Map = gamma.cmap\n"
    "    Access = 0\n"
    "    Side = Green\n"
    "    Length = -1\n"
    "  }\n"
    "}\n";

void test_parse() {
  ConfigTree config;
  config.parse_text(kConfigText);
  const auto defs = parse_robot_map_defs(config);
  check(defs.size() == 2, "two map definitions");
  if (defs.size() != 2) {
    return;
  }
  const auto& first = defs[0];
  check(first.id == 12 && first.name == "Alpha\r\nBeta",
        "id from block name, repeated name joined with CRLF");
  check(first.map == "alpha.cmap" && first.group == 0 && first.access == 1,
        "map, group, access");
  check(first.side == (kSideRed | kSideBlue) && first.length == 90,
        "side mask and length");
  check(first.planet_race == (kRacePeople | kRaceFei) && first.player_race == 0,
        "race masks");
  check(first.player_status == (kStatusTrader | kStatusWarrior),
        "player status mask");
  check(first.min_wins == -2 && first.max_wins == 5 && first.reiteration == 3,
        "signed wins and digit-only reiteration");
  check(first.reinforcements_disabled && first.terron &&
            !first.demo && first.after_liberation,
        "flags");
  check(first.gov_text_start == "GStart" && first.robots_win == "RWin" &&
            first.from_author == "Author",
        "text fields");

  const auto& second = defs[1];
  check(second.id == 7 && second.group == -1 && second.side == kSideGreen &&
            second.length == -1,
        "defaults for absent group, length and flags");
  check(find_robot_map_index(defs, 7).has_value() &&
            *find_robot_map_index(defs, 7) == 1 &&
            !find_robot_map_index(defs, 99).has_value(),
        "map index lookup");
}

void test_invalid() {
  ConfigTree empty;
  check(parse_robot_map_defs(empty).empty(), "missing RobotsMap block");

  ConfigTree duplicate;
  duplicate.parse_text(
      "RobotsMap {\nMap1 {\nName = A\n}\nMap1 {\nName = B\n}\n}\n");
  bool threw = false;
  try {
    (void)parse_robot_map_defs(duplicate);
  } catch (const std::runtime_error& error) {
    threw = std::string(error.what()) == "RobotMap.Id";
  }
  check(threw, "duplicate map id rejected");
}

} // namespace

int main() {
  test_parse();
  test_invalid();
  return failures == 0 ? 0 : 1;
}
