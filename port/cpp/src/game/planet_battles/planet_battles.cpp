#include "srhd/game/planet_battles/planet_battles.hpp"

#include "srhd/core/byte_reader.hpp"
#include "srhd/core/crc32.hpp"
#include "srhd/core/text.hpp"

#include <algorithm>
#include <stdexcept>

namespace srhd::game::planet_battles {
namespace {

// ExtractDigitsToIntW of source/core/EC_Str.pas: every digit character joins
// the value; everything else is skipped.
std::int32_t extract_digits_to_int(std::string_view text) noexcept {
  std::uint32_t value = 0;
  for (const char character : text) {
    if (character >= '0' && character <= '9') {
      value = value * 10u + static_cast<std::uint32_t>(character - '0');
    }
  }
  return static_cast<std::int32_t>(value);
}

// ExtractSignedDigitsToIntW of source/core/EC_Str.pas: same, but a leading
// '-' anywhere in the text negates the result.
std::int32_t extract_signed_digits_to_int(std::string_view text) noexcept {
  const bool negative = text.find('-') != std::string_view::npos;
  const std::int32_t value = extract_digits_to_int(text);
  return negative ? -value : value;
}

// ParseEnabledNameGI of source/ui/GI_Main.pas:157.
bool parse_enabled_name(std::string_view text) noexcept {
  return text == "Yes" || text == "yes" || text == "True" || text == "true" ||
         text == "TRUE" || text == "1";
}

// ParseRobotMapRaceMask of source/Globals.pas:2398.  'Any' and the empty text
// leave the mask empty; the race names join their bits.
std::uint32_t parse_race_mask(std::string_view text) noexcept {
  if (text.empty() || text == "Any") {
    return 0;
  }
  std::uint32_t mask = 0;
  const auto contains = [&text](std::string_view race) {
    return text.find(race) != std::string_view::npos;
  };
  if (contains("Maloc")) mask |= 1u << 0;
  if (contains("Peleng")) mask |= 1u << 1;
  if (contains("People") || contains("Human")) mask |= 1u << 2;
  if (contains("Fei")) mask |= 1u << 3;
  if (contains("Gaal")) mask |= 1u << 4;
  if (contains("Pirate")) mask |= 1u << 7;
  return mask;
}

std::u16string read_joined_field(const resources::ConfigTree& block,
                                 const std::string& path) {
  // ReadMapText of source/Globals.pas:2232: the repeated Name params join
  // with CRLF.  The entries carry the plain field name in file order.
  std::u16string joined;
  for (const resources::ConfigEntry& entry : block.entries()) {
    if (entry.kind == resources::ConfigEntryKind::kBlock ||
        entry.name != path) {
      continue;
    }
    if (!joined.empty()) {
      joined.push_back(u'\r');
      joined.push_back(u'\n');
    }
    for (const char character : entry.value) {
      joined.push_back(static_cast<char16_t>(character));
    }
  }
  return joined;
}

std::int32_t read_signed_field(const resources::ConfigTree& block,
                               const std::string& path) {
  return extract_signed_digits_to_int(block.get_param_or(path, ""));
}

} // namespace

std::vector<RobotMap> load_robot_maps(const resources::ConfigTree& language) {
  const resources::ConfigTree* root = language.find_block("RobotsMap");
  std::vector<RobotMap> maps;
  if (root == nullptr) {
    return maps;
  }
  maps.reserve(root->block_count());
  for (const resources::ConfigEntry& entry : root->entries()) {
    if (entry.kind != resources::ConfigEntryKind::kBlock ||
        entry.child == nullptr) {
      continue;
    }
    RobotMap map;
    // ExtractDigitsToIntW over the block name: the id is the digits of
    // "Map12", "PlanetaryBattle5" and so on.
    map.id = extract_digits_to_int(entry.name);
    for (const RobotMap& previous : maps) {
      if (previous.id == map.id) {
        throw std::runtime_error("RobotMap.Id");
      }
    }
    const resources::ConfigTree& block = *entry.child;
    map.name = read_joined_field(block, "Name");
    map.map = read_joined_field(block, "Map");
    const std::string group_text = block.get_param_or("Group", "");
    map.group = group_text.empty() ? -1 : read_signed_field(block, "Group");
    map.access = read_signed_field(block, "Access");
    const std::string side = block.get_param_or("Side", "");
    if (side.find("Red") != std::string::npos) {
      map.side |= 1;
    }
    if (side.find("Green") != std::string::npos) {
      map.side |= 2;
    }
    if (side.find("Blue") != std::string::npos) {
      map.side |= 4;
    }
    map.length = read_signed_field(block, "Length");
    map.planet_race = parse_race_mask(block.get_param_or("PlanetRace", ""));
    map.player_race = parse_race_mask(block.get_param_or("PlayerRace", ""));
    const std::string status = block.get_param_or("PlayerStatus", "");
    if (!status.empty() && status != "Any") {
      if (status.find("Trader") != std::string::npos) {
        map.player_status |= 1u << 0;
      }
      if (status.find("Pirate") != std::string::npos) {
        map.player_status |= 1u << 1;
      }
      if (status.find("Warrior") != std::string::npos) {
        map.player_status |= 1u << 2;
      }
    }
    map.min_wins = read_signed_field(block, "MinWins");
    map.max_wins = read_signed_field(block, "MaxWins");
    map.reiteration = extract_digits_to_int(block.get_param_or("Reiteration", ""));
    map.reinforcements_disabled =
        parse_enabled_name(block.get_param_or("ReinforcementsDisabled", ""));
    map.terron = parse_enabled_name(block.get_param_or("Terron", ""));
    map.demo = parse_enabled_name(block.get_param_or("Demo", ""));
    map.after_liberation =
        parse_enabled_name(block.get_param_or("AfterLiberation", ""));
    map.gov_text_start = read_joined_field(block, "GovTextStart");
    map.gov_text_win = read_joined_field(block, "GovTextWin");
    map.gov_text_loss = read_joined_field(block, "GovTextLoss");
    map.robots_start = read_joined_field(block, "RobotsStart");
    map.robots_win = read_joined_field(block, "RobotsWin");
    map.robots_loss = read_joined_field(block, "RobotsLoss");
    maps.push_back(std::move(map));
  }
  return maps;
}

const RobotMap* find_robot_map_by_name(const std::vector<RobotMap>& maps,
                                       const std::u16string& name) {
  for (const RobotMap& map : maps) {
    if (map.map == name) {
      return &map;
    }
  }
  return nullptr;
}

std::vector<std::int32_t> load_completion_data(
    const std::vector<std::uint8_t>& bytes) {
  if (bytes.size() < 8) {
    return {};
  }
  const std::uint32_t stored_crc = srhd::core::decode_u32_le(bytes.data());
  const std::uint32_t actual_crc = srhd::core::crc32_compute(
      bytes.data() + 4, bytes.size() - 4);
  if (stored_crc != actual_crc) {
    return {};
  }
  srhd::resources::ByteBuffer reader(bytes.data() + 4, bytes.size() - 4);
  const std::int32_t count = reader.get_i32();
  if (count < 0) {
    return {};
  }
  if (static_cast<std::size_t>(count) * 4u > reader.size() - reader.position()) {
    return {};
  }
  std::vector<std::int32_t> completion;
  completion.reserve(static_cast<std::size_t>(count));
  for (std::int32_t index = 0; index < count; ++index) {
    completion.push_back(reader.get_i32());
  }
  return completion;
}

std::vector<std::uint8_t> save_completion_data(
    const std::vector<std::int32_t>& completion) {
  srhd::resources::ByteBuffer out;
  out.add_u32(0);  // the crc word, filled below
  out.add_i32(static_cast<std::int32_t>(completion.size()));
  for (const std::int32_t value : completion) {
    out.add_i32(value);
  }
  const std::uint32_t crc = srhd::core::crc32_compute(
      out.bytes().data() + 4, out.bytes().size() - 4);
  out.set_u32_at(0, crc);
  return out.bytes();
}

void record_completion(std::vector<std::int32_t>& completion,
                       std::int32_t map_id, std::int32_t score,
                       std::int32_t level) {
  const std::size_t pair_count = completion.size() / 2;
  if (static_cast<std::size_t>(map_id) >= pair_count) {
    completion.resize(2u * (static_cast<std::size_t>(map_id) + 1), 0);
  }
  const std::size_t score_index = 2u * static_cast<std::size_t>(map_id);
  const std::size_t level_index = score_index + 1;
  if (completion[level_index] > level) {
    return;
  }
  if (completion[score_index] == 0 || completion[level_index] < level) {
    completion[score_index] = score;
  } else {
    completion[score_index] = std::min(completion[score_index], score);
  }
  completion[level_index] = level;
}

} // namespace srhd::game::planet_battles
