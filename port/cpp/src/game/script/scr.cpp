#include "srhd/game/script/scr.hpp"

#include <cmath>
#include <cstring>
#include <utility>

namespace srhd::game::script {
namespace {

std::uint16_t load_u16(const std::uint8_t* data, std::size_t offset) {
  std::uint16_t value = 0;
  std::memcpy(&value, data + offset, sizeof(value));
  return value;
}

std::uint32_t load_u32(const std::uint8_t* data, std::size_t offset) {
  std::uint32_t value = 0;
  std::memcpy(&value, data + offset, sizeof(value));
  return value;
}

// Mirrors TBufEC: little-endian primitives over a byte buffer with strict
// bounds checks; every short read raises ScrError.
class BufferReader {
public:
  explicit BufferReader(std::vector<std::uint8_t> bytes)
      : data_(std::move(bytes)) {}

  std::uint16_t get_u16() { return read_u16(2); }
  std::uint32_t get_u32() { return read_u32(4); }
  std::int32_t get_i32() { return static_cast<std::int32_t>(get_u32()); }
  std::uint8_t get_byte() {
    require(1);
    return data_[position_++];
  }
  bool get_bool() { return get_byte() != 0; }

  float get_f32() {
    const auto bits = get_u32();
    float value = 0.0f;
    static_assert(sizeof(bits) == sizeof(value));
    std::memcpy(&value, &bits, sizeof(value));
    if (std::isnan(value)) value = 0.0f;  // TBufEC.GetSingle NaN guard.
    return value;
  }

  double get_f64() {
    const auto low = get_u32();
    const auto high = get_u32();
    const auto bits = static_cast<std::uint64_t>(low) |
                      (static_cast<std::uint64_t>(high) << 32);
    double value = 0.0;
    static_assert(sizeof(bits) == sizeof(value));
    std::memcpy(&value, &bits, sizeof(value));
    if (std::isnan(value)) value = 0.0;  // TBufEC.GetDouble NaN guard.
    return value;
  }

  // TBufEC.ReadWideString: NUL-terminated UTF-16 without an explicit length.
  std::u16string read_wide_string() {
    std::size_t count = 0;
    const std::size_t available = (data_.size() - position_) / 2;
    while (count < available &&
           load_u16(data_.data(), position_ + count * 2) != 0) {
      ++count;
    }
    if (count == available) {
      throw ScrError("scr: truncated wide string");
    }
    std::u16string result;
    result.reserve(count);
    for (std::size_t index = 0; index < count; ++index) {
      result.push_back(
          static_cast<char16_t>(load_u16(data_.data(), position_ + index * 2)));
    }
    position_ += count * 2 + 2;
    return result;
  }

  std::size_t read_count() {
    const auto count = get_i32();
    if (count < 0) {
      throw ScrError("scr: negative record count");
    }
    return static_cast<std::size_t>(count);
  }

  void set_position(std::size_t position) {
    if (position > data_.size()) {
      throw ScrError("scr: set position is outside the payload");
    }
    position_ = position;
  }

  std::size_t remaining() const { return data_.size() - position_; }

private:
  void require(std::size_t count) const {
    if (count > data_.size() - position_) {
      throw ScrError("scr: unexpected end of buffer");
    }
  }

  std::uint16_t read_u16(std::size_t count) {
    require(count);
    const auto value = load_u16(data_.data(), position_);
    position_ += count;
    return value;
  }

  std::uint32_t read_u32(std::size_t count) {
    require(count);
    const auto value = load_u32(data_.data(), position_);
    position_ += count;
    return value;
  }

  std::vector<std::uint8_t> data_;
  std::size_t position_ = 0;
};

bool script_definition_bit(std::uint32_t value, int bit_index) {
  return ((value >> bit_index) & 1u) != 0u;
}

// DecodeScriptRaceMask / DecodeScriptGovernmentMask: bit 0 selects an
// explicit list, otherwise every element is selected.
std::uint32_t decode_race_mask(std::uint32_t value) {
  if (!script_definition_bit(value, 0)) return 0x1Fu;
  std::uint32_t result = 0;
  for (int index = 0; index < 5; ++index) {
    if (script_definition_bit(value, index + 1)) result |= 1u << index;
  }
  return result;
}

std::uint32_t decode_owner_mask(std::uint32_t value) {
  if (!script_definition_bit(value, 0)) return 0xFFu;
  std::uint32_t result = 0;
  for (int index = 0; index < 8; ++index) {
    if (script_definition_bit(value, index + 1)) result |= 1u << index;
  }
  // Bit 9 selects the player's current owner ID; no player in the decoder.
  return result;
}

std::uint32_t decode_economy_mask(std::uint32_t value) {
  if (!script_definition_bit(value, 0)) return 0x07u;
  std::uint32_t result = 0;
  if (script_definition_bit(value, 1)) result |= 1u << 0;
  if (script_definition_bit(value, 3)) result |= 1u << 1;
  if (script_definition_bit(value, 2)) result |= 1u << 2;
  return result;
}

std::uint32_t decode_ship_type_mask(std::uint32_t value) {
  if (!script_definition_bit(value, 0)) return 0x1FFu;
  std::uint32_t result = 0;
  for (int index = 0; index < 6; ++index) {
    if (script_definition_bit(value, index + 1)) result |= 1u << index;
  }
  if (script_definition_bit(value, 25)) result |= 1u << 7;
  for (int bit = 7; bit <= 24; ++bit) {
    if (script_definition_bit(value, bit)) {
      result |= 1u << 6;
      break;
    }
  }
  return result;
}

std::uint32_t decode_dominator_mask(std::uint32_t value, int kling_type) {
  if (!script_definition_bit(value, 0)) return 0x07u;
  static const int kSeriesBits[8][3] = {
      {7, 13, 19}, {8, 14, 20}, {9, 15, 21}, {10, 16, 22},
      {11, 17, 23}, {12, 18, 24}, {26, 28, 30}, {27, 29, 31},
  };
  std::uint32_t result = 0;
  for (int index = 0; index < 3; ++index) {
    if (script_definition_bit(value, kSeriesBits[kling_type][index])) {
      result |= 1u << index;
    }
  }
  return result;
}

// DecodeScriptItemOwner: values outside 0..7 become owner 6.
std::uint8_t decode_item_owner(std::int32_t value) {
  if (value >= 0 && value <= 7) return static_cast<std::uint8_t>(value);
  return 6;
}

void decode_ship_masks(std::uint32_t mask, ScriptShipRequirement& requirement) {
  requirement.ship_type_mask = decode_ship_type_mask(mask);
  for (int kling_type = 0; kling_type < 8; ++kling_type) {
    requirement.dominator_masks[kling_type] =
        decode_dominator_mask(mask, kling_type);
  }
}

void decode_ship_masks(std::uint32_t mask, ScriptGroup& group) {
  group.ship_type_mask = decode_ship_type_mask(mask);
  for (int kling_type = 0; kling_type < 8; ++kling_type) {
    group.dominator_masks[kling_type] = decode_dominator_mask(mask, kling_type);
  }
}

// D58: the host variables the original adds to every script's init-code scope
// (source/script/aScript.pas:3175-3181): EndState, CurShip, GABStatus,
// GQuestStatus, GRobotStatus, GVideoStatus and GAnswerData.
const std::vector<ScriptVariable>& host_script_variables() {
  static const std::vector<ScriptVariable> variables = [] {
    std::vector<ScriptVariable> list;
    const auto add = [&list](const char16_t* name, ScriptVariableKind kind) {
      ScriptVariable variable;
      variable.name = name;
      variable.kind = kind;
      list.push_back(variable);
    };
    add(u"EndState", ScriptVariableKind::kInt);
    add(u"CurShip", ScriptVariableKind::kDword);
    add(u"GABStatus", ScriptVariableKind::kInt);
    add(u"GQuestStatus", ScriptVariableKind::kInt);
    add(u"GRobotStatus", ScriptVariableKind::kInt);
    add(u"GVideoStatus", ScriptVariableKind::kInt);
    add(u"GAnswerData", ScriptVariableKind::kDword);
    return list;
  }();
  return variables;
}

ScriptVariable read_variable(BufferReader& buffer) {  ScriptVariable variable;
  variable.name = buffer.read_wide_string();
  const auto kind = buffer.get_byte();
  if (kind > static_cast<std::uint8_t>(ScriptVariableKind::kRef)) {
    throw ScrError("scr: unknown variable kind");
  }
  variable.kind = static_cast<ScriptVariableKind>(kind);
  switch (variable.kind) {
    case ScriptVariableKind::kInt:
      variable.int_value = buffer.get_i32();
      break;
    case ScriptVariableKind::kDword:
      variable.dword_value = buffer.get_u32();
      break;
    case ScriptVariableKind::kFloat:
      variable.float_value = buffer.get_f64();
      break;
    case ScriptVariableKind::kString:
      variable.string_value = buffer.read_wide_string();
      break;
    case ScriptVariableKind::kArray: {
      const auto count = buffer.read_count();
      variable.array_value.reserve(count);
      for (std::size_t index = 0; index < count; ++index) {
        variable.array_value.push_back(read_variable(buffer));
      }
      break;
    }
    default:
      break;  // vkEmpty / function-like kinds carry no payload.
  }
  return variable;
}

ScriptPlaceKind read_place_kind(BufferReader& buffer) {
  const auto kind = buffer.get_i32();
  if (kind < 0 || kind > 6) {
    throw ScrError("scr: unknown place kind");
  }
  return static_cast<ScriptPlaceKind>(kind);
}

void load_stars(BufferReader& buffer, ScriptDefinition& definition) {
  const bool legacy_layout = definition.version < 7;
  const auto count = buffer.read_count();
  definition.stars.resize(count);
  for (auto& star : definition.stars) {
    star.name = buffer.read_wide_string();
    star.constellation_index = buffer.get_i32();
    if (legacy_layout) buffer.get_bool();  // unused pre-v7 flag
    star.reject_hostile_presence = buffer.get_bool();
    star.protect_star = buffer.get_bool();

    const auto constraint_count = buffer.read_count();
    star.constraints.resize(constraint_count);
    for (auto& constraint : star.constraints) {
      constraint.other_star = buffer.get_i32();
      if (legacy_layout) buffer.get_i32();
      constraint.min_distance = buffer.get_i32();
      constraint.max_distance = buffer.get_i32();
      if (legacy_layout) {
        buffer.get_i32();
        buffer.get_i32();
        buffer.get_i32();
      }
      constraint.require_black_hole = buffer.get_bool();
    }

    const auto planet_count = buffer.read_count();
    star.planets.resize(planet_count);
    for (auto& planet : star.planets) {
      planet.name = buffer.read_wide_string();
      planet.race_mask = decode_race_mask(buffer.get_u32());
      planet.owner_mask = decode_owner_mask(buffer.get_u32());
      planet.economy_mask = decode_economy_mask(buffer.get_u32());
      planet.government_mask = decode_race_mask(buffer.get_u32());
      planet.min_orbit_percent = buffer.get_i32();
      planet.max_orbit_percent = buffer.get_i32();
      planet.definition_text = buffer.read_wide_string();
    }

    const auto requirement_count = buffer.read_count();
    star.ship_requirements.resize(requirement_count);
    for (auto& requirement : star.ship_requirements) {
      requirement.count = buffer.get_i32();
      requirement.owner_mask = decode_owner_mask(buffer.get_u32());
      decode_ship_masks(buffer.get_u32(), requirement);
      requirement.player_only = buffer.get_bool();
      requirement.min_speed = buffer.get_i32();
      requirement.max_speed = buffer.get_i32();
      requirement.weapon_requirement = buffer.get_i32();
      requirement.min_cargo_hook_level = buffer.get_i32();
      requirement.min_free_cargo_space = buffer.get_i32();
      if (legacy_layout) {
        buffer.get_i32();
        buffer.get_i32();
      }
      requirement.min_trader_status = buffer.get_i32();
      requirement.max_trader_status = buffer.get_i32();
      requirement.min_warrior_status = buffer.get_i32();
      requirement.max_warrior_status = buffer.get_i32();
      requirement.min_pirate_status = buffer.get_i32();
      requirement.max_pirate_status = buffer.get_i32();
      if (legacy_layout) {
        buffer.get_i32();
        buffer.get_i32();
      }
      requirement.min_strength = buffer.get_f32();
      requirement.max_strength = buffer.get_f32();
      requirement.station_names = buffer.read_wide_string();
      if (!requirement.station_names.empty()) {
        requirement.ship_type_mask |= 1u << 8;
      }
    }
  }
}

void load_places(BufferReader& buffer, ScriptDefinition& definition) {
  const auto count = buffer.read_count();
  definition.places.resize(count);
  for (auto& place : definition.places) {
    place.name = buffer.read_wide_string();
    place.origin_var_name = buffer.read_wide_string();
    place.kind = read_place_kind(buffer);
    switch (place.kind) {
      case ScriptPlaceKind::kPolar:
        place.angle_offset = buffer.get_f32();
        place.distance_scale = buffer.get_f32();
        place.radius = buffer.get_i32();
        break;
      case ScriptPlaceKind::kPlanetPosition:
        place.target_var_name = buffer.read_wide_string();
        place.radius = buffer.get_i32();
        break;
      case ScriptPlaceKind::kDockedPlanet:
        place.target_var_name = buffer.read_wide_string();
        break;
      case ScriptPlaceKind::kStarDirection:
        place.target_var_name = buffer.read_wide_string();
        place.distance_scale = buffer.get_f32();
        place.radius = buffer.get_i32();
        place.angle_offset = buffer.get_f32();
        break;
      case ScriptPlaceKind::kScriptItem:
        place.target_var_name = buffer.read_wide_string();
        place.radius = buffer.get_i32();
        break;
      case ScriptPlaceKind::kGroupCentroid:
        place.target_var_name = buffer.read_wide_string();
        place.distance_scale = buffer.get_f32();
        place.radius = buffer.get_i32();
        place.angle_offset = buffer.get_f32();
        break;
      case ScriptPlaceKind::kCoordinates:
        place.target_var_name = buffer.read_wide_string();
        place.target_var_name2 = buffer.read_wide_string();
        place.radius = buffer.get_i32();
        break;
    }
  }
}

void load_items(BufferReader& buffer, ScriptDefinition& definition) {
  const auto count = buffer.read_count();
  definition.items.resize(count);
  for (auto& item : definition.items) {
    item.name = buffer.read_wide_string();
    item.location_var_name = buffer.read_wide_string();
    item.definition_kind = buffer.get_i32();
    item.definition_type = buffer.get_i32();
    item.weight = buffer.get_i32();
    item.level = buffer.get_i32();
    item.definition_value1c = buffer.get_i32();
    item.owner_id = decode_item_owner(buffer.get_i32());
    item.config_name = buffer.read_wide_string();
  }
}

void load_groups(BufferReader& buffer, ScriptDefinition& definition) {
  const bool legacy_layout = definition.version < 7;
  const auto count = buffer.read_count();
  definition.groups.resize(count);
  for (auto& group : definition.groups) {
    group.name = buffer.read_wide_string();
    group.planet_var_name = buffer.read_wide_string();
    group.initial_state_index = buffer.get_i32();
    group.owner_mask = decode_owner_mask(buffer.get_u32());
    decode_ship_masks(buffer.get_u32(), group);
    group.min_count = buffer.get_i32();
    group.max_count = buffer.get_i32();
    group.min_speed = buffer.get_i32();
    group.max_speed = buffer.get_i32();
    group.weapon_requirement = buffer.get_i32();
    group.min_cargo_hook_level = buffer.get_i32();
    group.min_free_cargo_space = buffer.get_i32();
    if (legacy_layout) buffer.get_i32();
    group.include_player = buffer.get_bool();
    if (legacy_layout) {
      buffer.get_i32();
      buffer.get_i32();
      buffer.get_i32();
      buffer.get_i32();
    }
    group.min_trader_status = buffer.get_i32();
    group.max_trader_status = buffer.get_i32();
    group.min_warrior_status = buffer.get_i32();
    group.max_warrior_status = buffer.get_i32();
    group.min_pirate_status = buffer.get_i32();
    group.max_pirate_status = buffer.get_i32();
    group.max_distance_from_planet = buffer.get_i32();
    group.definition_text = buffer.read_wide_string();
    group.min_strength = buffer.get_f32();
    group.max_strength = buffer.get_f32();
    group.station_names = buffer.read_wide_string();
    if (!group.station_names.empty()) {
      group.ship_type_mask |= 1u << 8;
    }
  }
}

void load_group_relations(BufferReader& buffer, ScriptDefinition& definition) {
  const auto count = buffer.read_count();
  definition.group_relations.resize(count);
  for (auto& relation : definition.group_relations) {
    relation.group1 = buffer.get_i32();
    relation.group2 = buffer.get_i32();
    relation.relation1_to2 = buffer.get_i32();
    relation.relation2_to1 = buffer.get_i32();
    relation.min_combat_balance = buffer.get_f32();
    relation.max_combat_balance = buffer.get_f32();
  }
}

void load_states(BufferReader& buffer, ScriptDefinition& definition) {
  const auto count = buffer.read_count();
  definition.states.resize(count);
  for (auto& state : definition.states) {
    state.name = buffer.read_wide_string();
    state.state_kind = buffer.get_i32();
    // sskIdle = 0, sskNormalAI = 5: no target variable for these kinds.
    if (state.state_kind != 0 && state.state_kind != 5) {
      state.target_var_name = buffer.read_wide_string();
    }
    const auto enemy_count = buffer.read_count();
    state.enemy_group_names.resize(enemy_count);
    for (auto& enemy_name : state.enemy_group_names) {
      enemy_name = buffer.read_wide_string();
    }
    state.pickup_item_var_name = buffer.read_wide_string();
    state.pickup_nearby_items = buffer.get_bool();
    state.auxiliary_text = buffer.read_wide_string();
    state.on_action_text = buffer.read_wide_string();
    state.entry_code = buffer.read_wide_string();
    state.state_code = buffer.read_wide_string();
  }
}

void load_dialogs(BufferReader& buffer, ScriptDefinition& definition) {
  const auto count = buffer.read_count();
  definition.dialogs.resize(count);
  for (auto& dialog : definition.dialogs) {
    dialog.name = buffer.read_wide_string();
    dialog.code = buffer.read_wide_string();
  }

  const auto message_count = buffer.read_count();
  definition.dialog_messages.resize(message_count);
  for (auto& message : definition.dialog_messages) {
    message.name = buffer.read_wide_string();
    message.code = buffer.read_wide_string();
  }

  const auto answer_count = buffer.read_count();
  definition.dialog_answers.resize(answer_count);
  for (auto& answer : definition.dialog_answers) {
    answer.name = buffer.read_wide_string();
    answer.answer_code = buffer.read_wide_string();
    answer.action_code = buffer.read_wide_string();
  }
}

} // namespace

ScriptDefinition LoadScriptDefinition(std::vector<std::uint8_t> bytes) {
  ScriptDefinition definition;
  // D8c: keep the container bytes so a running script can be restored from a
  // save without the package.
  definition.raw_bytes = bytes;
  BufferReader buffer(std::move(bytes));

  definition.version = buffer.get_u32();
  if (definition.version < 5 || definition.version > 8) {
    throw ScrError("scr: incorrect script version");
  }
  // D58: the container starts with the shared variable block the original
  // reads into GlobalScriptVariables (source/script/aScript.pas:1207) - the
  // scope every script of the series links against - and the local block it
  // reads into InitCode.LocalVar (aScript.pas:2825).  The header holds the
  // version, the offset of the local block and two filler words; the shared
  // block follows right away.
  buffer.set_position(4);
  const std::size_t local_position = buffer.get_u16();
  buffer.set_position(8);
  const auto shared_count = buffer.read_count();
  // A variable record is at least a name terminator and a kind byte, so a
  // count larger than the remaining payload means the block is not there.
  if (shared_count > buffer.remaining() / 3) {
    throw ScrError("scr: shared variable count is outside the payload");
  }
  definition.shared_variables.reserve(shared_count);
  for (std::size_t index = 0; index < shared_count; ++index) {
    definition.shared_variables.push_back(read_variable(buffer));
  }
  buffer.set_position(local_position);

  const auto variable_count = buffer.read_count();
  if (variable_count > buffer.remaining() / 3) {
    throw ScrError("scr: local variable count is outside the payload");
  }
  definition.local_variables.reserve(variable_count + 7);
  for (std::size_t index = 0; index < variable_count; ++index) {
    definition.local_variables.push_back(read_variable(buffer));
  }
  // D58: the host variables every script gets in its init-code scope
  // (source/script/aScript.pas:3175-3181).  The original adds them to
  // InitCode.LocalVar right after loading the container, so the mission
  // scripts read them like ordinary local variables.
  for (const ScriptVariable& host : host_script_variables()) {
    definition.local_variables.push_back(host);
  }

  // Constellations are created without reading any payload.
  definition.constellations.resize(buffer.read_count());

  load_stars(buffer, definition);
  load_places(buffer, definition);
  load_items(buffer, definition);
  load_groups(buffer, definition);
  load_group_relations(buffer, definition);

  definition.init_code = buffer.read_wide_string();
  definition.turn_code = buffer.read_wide_string();
  if (definition.version > 5) {
    definition.auxiliary_code = buffer.read_wide_string();
  }

  load_states(buffer, definition);
  load_dialogs(buffer, definition);
  return definition;
}

} // namespace srhd::game::script
