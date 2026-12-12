#pragma once

#include "srhd/game/script_fun/script_fun.hpp"
#include "srhd/resources/config_tree.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace srhd::game::planet_battles {

// TRobotMap (source/Globals.pas:312), one RobotsMap block of CFG/<Lang>/Lang.dat.
struct RobotMap {
  std::int32_t id = 0;
  std::u16string name;
  std::int32_t group = -1;
  std::int32_t access = 0;
  std::int32_t side = 0;  // Red=1, Green=2, Blue=4.
  std::int32_t length = 0;
  std::u16string map;
  std::uint32_t planet_race = 0;  // TOwnerMask; empty mask = Any.
  std::uint32_t player_race = 0;  // TOwnerMask; empty mask = Any.
  std::uint32_t player_status = 0;  // TRangerCareerSet bit 0..2; empty = Any.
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

// InitializeRobotMapDefinitions (source/Globals.pas:2224): reads the RobotsMap
// blocks of the language config in block order; duplicate ids raise.
std::vector<RobotMap> load_robot_maps(const resources::ConfigTree& language);

// FindRobotMapByName of SF_MarkRobotsMapAsUsed (aScriptFun.pas:7452): the map
// whose `map` field equals `name`, nullptr when absent.
const RobotMap* find_robot_map_by_name(const std::vector<RobotMap>& maps,
                                       const std::u16string& name);

// LoadCompletionData of fLoadRobot.pas:820: crc32 over the payload checked
// against the leading word, then the integer list.  An empty vector means "no
// data" - the original silently aborts on any error.
std::vector<std::int32_t> load_completion_data(
    const std::vector<std::uint8_t>& bytes);

// SaveCompletionData of fLoadRobot.pas:838: the leading crc32 word over the
// payload followed by the count and the integers.
std::vector<std::uint8_t> save_completion_data(
    const std::vector<std::int32_t>& completion);

// RecordCompletion of fLoadRobot.pas:869: the pair (score, level) per map id;
// the level only grows, the score only shrinks.
void record_completion(std::vector<std::int32_t>& completion,
                       std::int32_t map_id, std::int32_t score,
                       std::int32_t level);

} // namespace srhd::game::planet_battles
