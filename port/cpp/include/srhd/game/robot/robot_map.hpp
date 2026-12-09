#pragma once

#include "srhd/resources/config_tree.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace srhd::game::robot {

inline constexpr std::uint8_t kSideRed = 0x01;
inline constexpr std::uint8_t kSideGreen = 0x02;
inline constexpr std::uint8_t kSideBlue = 0x04;

inline constexpr std::uint8_t kRaceMaloc = 0x01;
inline constexpr std::uint8_t kRacePeleng = 0x02;
inline constexpr std::uint8_t kRacePeople = 0x04;
inline constexpr std::uint8_t kRaceFei = 0x08;
inline constexpr std::uint8_t kRaceGaal = 0x10;

inline constexpr std::uint8_t kStatusTrader = 0x01;
inline constexpr std::uint8_t kStatusPirate = 0x02;
inline constexpr std::uint8_t kStatusWarrior = 0x04;

struct RobotMapSpec {
  std::int32_t id = -1;
  std::string name;
  std::string map;
  std::int32_t group = -1;
  std::int32_t access = 0;
  std::int32_t side = 0;
  std::int32_t length = 0;
  std::uint8_t planet_race = 0;
  std::uint8_t player_race = 0;
  std::uint8_t player_status = 0;
  std::int32_t min_wins = 0;
  std::int32_t max_wins = 0;
  std::int32_t reiteration = 0;
  bool reinforcements_disabled = false;
  bool terron = false;
  bool demo = false;
  bool after_liberation = false;
  std::string gov_text_start;
  std::string gov_text_win;
  std::string gov_text_loss;
  std::string robots_start;
  std::string robots_win;
  std::string robots_loss;
  std::string from_author;
};

std::vector<RobotMapSpec> parse_robot_map_defs(
    const srhd::resources::ConfigTree& config);

std::optional<std::size_t> find_robot_map_index(
    const std::vector<RobotMapSpec>& defs, std::int32_t id);

} // namespace srhd::game::robot
