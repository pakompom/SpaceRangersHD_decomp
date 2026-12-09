#include "srhd/game/robot/robot_map.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>

namespace srhd::game::robot {
namespace {

constexpr std::string_view kRootBlock = "RobotsMap";

std::uint32_t digits_to_u32(std::string_view text) {
  std::uint32_t value = 0;
  for (const char unit : text) {
    if (unit >= '0' && unit <= '9') {
      value = value * 10u + static_cast<std::uint32_t>(unit - '0');
    }
  }
  return value;
}

std::int32_t signed_digits_to_i32(std::string_view text) {
  std::uint32_t value = 0;
  bool negative = false;
  for (const char unit : text) {
    if (unit >= '0' && unit <= '9') {
      value = value * 10u + static_cast<std::uint32_t>(unit - '0');
    } else if (unit == '-' && value == 0) {
      negative = true;
    }
  }
  return static_cast<std::int32_t>(negative ? ~value + 1u : value);
}

std::string read_text(const srhd::resources::ConfigTree& block,
                      std::string_view name) {
  std::string result;
  bool first = true;
  for (const auto& entry : block.entries()) {
    if (entry.kind != srhd::resources::ConfigEntryKind::kString ||
        entry.name != name) {
      continue;
    }
    if (!first) {
      result += "\r\n";
    }
    first = false;
    result += entry.value;
  }
  return result;
}

bool parse_enabled(std::string_view text) {
  return text == "Yes" || text == "yes" || text == "True" ||
         text == "true" || text == "TRUE" || text == "1";
}

std::uint8_t parse_race_mask(std::string_view text) {
  if (text.empty() || text == "Any") {
    return 0;
  }
  std::uint8_t mask = 0;
  if (text.find("Maloc") != std::string_view::npos) {
    mask |= kRaceMaloc;
  }
  if (text.find("Peleng") != std::string_view::npos) {
    mask |= kRacePeleng;
  }
  if (text.find("People") != std::string_view::npos) {
    mask |= kRacePeople;
  }
  if (text.find("Fei") != std::string_view::npos) {
    mask |= kRaceFei;
  }
  if (text.find("Gaal") != std::string_view::npos) {
    mask |= kRaceGaal;
  }
  return mask;
}

std::uint8_t parse_status_mask(std::string_view text) {
  if (text.empty() || text == "Any") {
    return 0;
  }
  std::uint8_t mask = 0;
  if (text.find("Trader") != std::string_view::npos) {
    mask |= kStatusTrader;
  }
  if (text.find("Pirate") != std::string_view::npos) {
    mask |= kStatusPirate;
  }
  if (text.find("Warrior") != std::string_view::npos) {
    mask |= kStatusWarrior;
  }
  return mask;
}

std::int32_t parse_side(std::string_view text) {
  std::int32_t side = 0;
  if (text.find("Red") != std::string_view::npos) {
    side |= kSideRed;
  }
  if (text.find("Green") != std::string_view::npos) {
    side |= kSideGreen;
  }
  if (text.find("Blue") != std::string_view::npos) {
    side |= kSideBlue;
  }
  return side;
}

RobotMapSpec parse_map_block(const srhd::resources::ConfigTree& block,
                             std::int32_t id) {
  RobotMapSpec spec;
  spec.id = id;
  spec.name = read_text(block, "Name");
  spec.map = read_text(block, "Map");
  const std::string group_text = read_text(block, "Group");
  spec.group = group_text.empty() ? -1 : signed_digits_to_i32(group_text);
  spec.access = signed_digits_to_i32(read_text(block, "Access"));
  spec.side = parse_side(read_text(block, "Side"));
  spec.length = signed_digits_to_i32(read_text(block, "Length"));
  spec.planet_race = parse_race_mask(read_text(block, "PlanetRace"));
  spec.player_race = parse_race_mask(read_text(block, "PlayerRace"));
  spec.player_status = parse_status_mask(read_text(block, "PlayerStatus"));
  spec.min_wins = signed_digits_to_i32(read_text(block, "MinWins"));
  spec.max_wins = signed_digits_to_i32(read_text(block, "MaxWins"));
  spec.reiteration = static_cast<std::int32_t>(
      digits_to_u32(read_text(block, "Reiteration")));
  spec.reinforcements_disabled =
      parse_enabled(read_text(block, "ReinforcementsDisabled"));
  spec.terron = parse_enabled(read_text(block, "Terron"));
  spec.demo = parse_enabled(read_text(block, "Demo"));
  spec.after_liberation = parse_enabled(read_text(block, "AfterLiberation"));
  spec.gov_text_start = read_text(block, "GovTextStart");
  spec.gov_text_win = read_text(block, "GovTextWin");
  spec.gov_text_loss = read_text(block, "GovTextLoss");
  spec.robots_start = read_text(block, "RobotsStart");
  spec.robots_win = read_text(block, "RobotsWin");
  spec.robots_loss = read_text(block, "RobotsLoss");
  spec.from_author = read_text(block, "FromAuthor");
  return spec;
}

} // namespace

std::vector<RobotMapSpec> parse_robot_map_defs(
    const srhd::resources::ConfigTree& config) {
  std::vector<RobotMapSpec> defs;
  const auto* root = config.find_block(kRootBlock);
  if (root == nullptr) {
    return defs;
  }
  for (const auto& entry : root->entries()) {
    if (entry.kind != srhd::resources::ConfigEntryKind::kBlock ||
        !entry.child) {
      continue;
    }
    const auto id = static_cast<std::int32_t>(digits_to_u32(entry.name));
    const auto duplicate = std::find_if(
        defs.begin(), defs.end(), [id](const RobotMapSpec& spec) {
          return spec.id == id;
        });
    if (duplicate != defs.end()) {
      throw std::runtime_error("RobotMap.Id");
    }
    defs.push_back(parse_map_block(*entry.child, id));
  }
  return defs;
}

std::optional<std::size_t> find_robot_map_index(
    const std::vector<RobotMapSpec>& defs, std::int32_t id) {
  for (std::size_t index = 0; index < defs.size(); ++index) {
    if (defs[index].id == id) {
      return index;
    }
  }
  return std::nullopt;
}

} // namespace srhd::game::robot
