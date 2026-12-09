#include "srhd/game/galaxy/galaxy_serialization.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

namespace srhd::game::galaxy {

GalaxyFormatError::GalaxyFormatError(const std::string& message)
    : std::runtime_error(message) {}

void check_galaxy_version(std::uint32_t version) {
  if (version < kMinimumLoadableSaveVersion ||
      version > kCurrentSaveVersion) {
    throw GalaxyFormatError("unsupported galaxy save version " +
                            std::to_string(version));
  }
  if (version != kCurrentSaveVersion) {
    throw GalaxyFormatError(
        "galaxy projection supports only save version 167, got " +
        std::to_string(version));
  }
}

namespace {

void require_count(std::uint16_t value, const char* name) {
  if (value > kMaxEntityCount) {
    throw GalaxyFormatError(std::string("galaxy count exceeds ") +
                            std::to_string(kMaxEntityCount) + ": " + name);
  }
}

void require_wide_string(const std::u16string& value, const char* name) {
  if (value.size() > kMaxWideStringUnits) {
    throw GalaxyFormatError(std::string("wide string too long: ") + name);
  }
  if (value.find(u'\0') != std::u16string::npos) {
    throw GalaxyFormatError(std::string("embedded NUL in wide string: ") +
                            name);
  }
}

void write_wide_string_z(const std::u16string& value,
                         srhd::resources::ByteBuffer& out) {
  require_wide_string(value, "wide string");
  out.add_wide_string_z(value);
}

void write_rules(const GalaxyCustomRules& rules,
                 srhd::resources::ByteBuffer& out) {
  out.add_bool(rules.enabled);
  out.add_byte(rules.dominator_strength);
  out.add_byte(rules.dominator_aggression);
  out.add_byte(rules.dominator_spawn);
  out.add_byte(rules.pirate_aggression);
  out.add_byte(rules.coalition_aggression);
  out.add_byte(rules.asteroid_modifier);
  out.add_byte(rules.sun_damage_modifier);
  out.add_byte(rules.extra_inventions);
  out.add_byte(rules.acryn_modifier);
  out.add_byte(rules.node_drop_modifier);
  out.add_byte(rules.arcade_drop_value_modifier);
  out.add_byte(rules.drop_value_modifier);
  out.add_byte(rules.agricultural_planet_weight);
  out.add_byte(rules.mixed_planet_weight);
  out.add_byte(rules.industrial_planet_weight);
  out.add_byte(rules.extra_rangers);
  out.add_byte(rules.arcade_hitpoints_modifier);
  out.add_byte(rules.arcade_damage_modifier);
  out.add_byte(rules.ai_junk_tolerance);
  out.add_bool(rules.chaotic_random);
  out.add_bool(rules.unrestricted_equipment_knowledge);
  out.add_bool(rules.stations_near_stars);
  out.add_bool(rules.full_station_targeting);
  out.add_bool(rules.special_ships);
  out.add_bool(rules.zero_starting_experience);
  out.add_bool(rules.arcade_battle_royale);
  out.add_bool(rules.dominator_racial_weapons);
  out.add_bool(rules.start_in_center);
  out.add_bool(rules.max_range_missiles);
  out.add_bool(rules.old_hyperspace);
  out.add_bool(rules.pirate_nodes);
  out.add_bool(rules.ai_use_shops);
  out.add_bool(rules.stations_use_shop);
  out.add_bool(rules.duplicate_artefacts);
  out.add_byte(rules.hull_growth);
  out.add_bool(rules.arcade_equipment_change);
  out.add_bool(rules.old_speed_calculation);
  out.add_bool(rules.old_missile_bonuses);
  out.add_bool(false);
  out.add_bool(false);
  out.add_bool(false);
  out.add_bool(false);
  out.add_bool(false);
}

void write_galaxy_state(const GalaxyState& state,
                        srhd::resources::ByteBuffer& out) {
  write_wide_string_z(state.selected_mods, out);
  out.add_u32(state.generation_seed);
  out.add_u32(state.random_state);
  out.add_i32(state.average_ranger_capital);
  out.add_i32(state.max_ranger_wealth);
  out.add_f32(state.average_ranger_strength);
  out.add_f32(state.best_ranger_strength);
  out.add_bool(state.tamper_detected);
  out.add_bool(state.flag0a);
  out.add_i32(0);
  out.add_i32(state.cheat_points);
  out.add_i32(state.save_count);
  out.add_i32(state.load_count);

  require_count(state.custom_weapon_type_count, "custom weapon types");
  require_count(state.constellation_count, "constellations");
  require_count(state.star_count, "stars");
  require_count(state.hole_count, "holes");
  require_count(state.stored_item_count, "stored items");
  require_count(state.jump_gate_count, "jump gates");
  require_count(state.planet_count, "planets");
  require_count(state.ranger_count, "rangers");
  out.add_u16(state.custom_weapon_type_count);
  out.add_u16(state.constellation_count);
  out.add_u16(state.star_count);
  out.add_u16(state.hole_count);
  out.add_u16(state.stored_item_count);
  out.add_u16(state.jump_gate_count);
  out.add_u16(state.planet_count);
  out.add_u16(state.ranger_count);
  for (const std::int32_t quota : state.ranger_spawn_quotas) {
    out.add_i32(quota);
  }
  out.add_u32(state.keller_target_star_id);
  out.add_i32(state.keller_mission_state);
  require_count(state.temporary_shop_slot_count, "temporary shop slots");
  out.add_u16(state.temporary_shop_slot_count);

  out.add_byte(0);
  out.add_i32(0);
  out.add_u16(state.pirate_count);
  out.add_u16(state.pirate_clan_count);
  out.add_u16(state.transport_count);
  out.add_u32(static_cast<std::uint32_t>(state.current_turn));
  for (const std::uint8_t level : state.difficulty_levels) {
    out.add_byte(level);
  }
  out.add_u32(state.player_ranger_id);
  out.add_u32(state.pending_player_follow_target_id);
  out.add_u32(state.blazer_ship_id);
  out.add_u32(state.keller_ship_id);
  out.add_u32(state.terron_ship_id);
  out.add_u32(state.player_star_id);
  out.add_u32(state.piece_creator_target_star_id);
  for (const std::uint32_t id : state.eminent_career_ship_ids) {
    out.add_u32(id);
  }
  out.add_u32(state.reserved_message_counter);
  out.add_u32(state.turns_since_last_ship_message);
  out.add_f32(state.checksum_scalar_d0);
  for (const DominatorResearch& research : state.dominator_research) {
    out.add_f32(research.progress);
    out.add_u32(research.material);
  }
  out.add_f32(state.checksum_scalar_ec);
  out.add_i32(state.war_delta_win[1]);
  out.add_i32(state.war_delta_win[2]);
  out.add_i32(state.war_delta_win[0]);

  out.add_i32(state.integrity_value10);
  out.add_i32(state.integrity_status);
  out.add_i32(state.integrity_error);
  out.add_i32(state.integrity_checksum);
  require_count(state.ships_in_transit_count, "ships in transit");
  out.add_u16(state.ships_in_transit_count);
  out.add_i32(state.terron_weapon_lock_turn);
  out.add_i32(state.terron_grow_lock_turn);
  out.add_i32(state.terron_landing_lock_turn);
  out.add_i32(state.terron_to_star_turn);
  out.add_i32(state.keller_leave_turn);
  out.add_u32(state.keller_research_target_star_id);
  out.add_u32(state.blazer_landing_planet_id);
  out.add_i32(state.blazer_self_destruct_turn);
  out.add_i32(state.terron_series_resolved_turn);
  out.add_i32(state.keller_series_resolved_turn);
  out.add_i32(state.blazer_series_resolved_turn);
  out.add_i32(state.pirate_win_turn);
  out.add_i32(state.pirate_win_type);
  out.add_i32(state.coalition_defeated_turn);
  out.add_bool(state.graph_dominator_surfaces_enabled);
  out.add_byte(state.space_effect_kind);
  out.add_bool(state.iron_will);
  out.add_byte(state.dominator_mod_level);
  out.add_byte(state.technic_mod_enabled);
  out.add_byte(state.ammo_mod_enabled);
  out.add_byte(state.god_mod_enabled);
  out.add_byte(state.ultra_scan_mod_enabled);
  out.add_byte(state.stasis_mod_enabled);
  out.add_u32(state.next_planet_news_id);
  out.add_i32(state.next_special_station_service_turn);

  out.add_u32(state.next_ship_id);
  out.add_u32(state.next_item_id);
  out.add_u32(state.generation_machine_hash);
  out.add_bool(state.editable_state_applied);
  write_wide_string_z(state.finalization_name_encoded, out);
  write_rules(state.custom_rules, out);
}

class GalaxyReader {
public:
  GalaxyReader(const std::uint8_t* data, std::size_t size,
               std::uint32_t version)
      : data_(data), reader_(data, size), version_(version) {
    if (data == nullptr && size != 0) {
      throw GalaxyFormatError("galaxy buffer is null with nonzero size");
    }
  }

  std::uint32_t version() const noexcept { return version_; }
  std::size_t remaining() const noexcept { return reader_.remaining(); }

  std::uint8_t read_u8() {
    if (reader_.remaining() < 1) {
      throw GalaxyFormatError("galaxy buffer truncated at byte " +
                              std::to_string(reader_.offset()));
    }
    const std::uint8_t value = data_[reader_.offset()];
    reader_.skip(1);
    return value;
  }

  bool read_bool() {
    const std::uint8_t value = read_u8();
    if (value > 1) {
      throw GalaxyFormatError("non-canonical boolean in galaxy state");
    }
    return value != 0;
  }

  std::uint16_t read_u16() { return reader_.read_u16(); }
  std::uint32_t read_u32() { return reader_.read_u32(); }
  std::int32_t read_i32() { return reader_.read_i32(); }
  float read_f32() { return reader_.read_f32(); }

  std::uint16_t read_count(const char* name) {
    const std::uint16_t value = read_u16();
    require_count(value, name);
    return value;
  }

  std::u16string read_wide_string_z() {
    std::u16string value;
    for (std::size_t index = 0; index < kMaxWideStringUnits; ++index) {
      const std::uint16_t unit = read_u16();
      if (unit == 0) {
        return value;
      }
      value.push_back(static_cast<char16_t>(unit));
    }
    throw GalaxyFormatError("unterminated or oversized wide string");
  }

  void require_byte(std::uint8_t expected, const char* name) {
    if (read_u8() != expected) {
      throw GalaxyFormatError(std::string("invalid ") + name);
    }
  }

  void require_i32(std::int32_t expected, const char* name) {
    if (read_i32() != expected) {
      throw GalaxyFormatError(std::string("invalid ") + name);
    }
  }

private:
  const std::uint8_t* data_;
  srhd::core::ByteReader reader_;
  std::uint32_t version_;
};

GalaxyCustomRules read_rules(GalaxyReader& reader) {
  GalaxyCustomRules rules;
  rules.enabled = reader.read_bool();
  rules.dominator_strength = reader.read_u8();
  rules.dominator_aggression = reader.read_u8();
  rules.dominator_spawn = reader.read_u8();
  rules.pirate_aggression = reader.read_u8();
  rules.coalition_aggression = reader.read_u8();
  rules.asteroid_modifier = reader.read_u8();
  rules.sun_damage_modifier = reader.read_u8();
  rules.extra_inventions = reader.read_u8();
  rules.acryn_modifier = reader.read_u8();
  rules.node_drop_modifier = reader.read_u8();
  rules.arcade_drop_value_modifier = reader.read_u8();
  rules.drop_value_modifier = reader.read_u8();
  rules.agricultural_planet_weight = reader.read_u8();
  rules.mixed_planet_weight = reader.read_u8();
  rules.industrial_planet_weight = reader.read_u8();
  rules.extra_rangers = reader.read_u8();
  rules.arcade_hitpoints_modifier = reader.read_u8();
  rules.arcade_damage_modifier = reader.read_u8();
  rules.ai_junk_tolerance = reader.read_u8();
  rules.chaotic_random = reader.read_bool();
  rules.unrestricted_equipment_knowledge = reader.read_bool();
  rules.stations_near_stars = reader.read_bool();
  rules.full_station_targeting = reader.read_bool();
  rules.special_ships = reader.read_bool();
  rules.zero_starting_experience = reader.read_bool();
  rules.arcade_battle_royale = reader.read_bool();
  rules.dominator_racial_weapons = reader.read_bool();
  rules.start_in_center = reader.read_bool();
  rules.max_range_missiles = reader.read_bool();
  rules.old_hyperspace = reader.read_bool();
  rules.pirate_nodes = reader.read_bool();
  rules.ai_use_shops = reader.read_bool();
  rules.stations_use_shop = reader.read_bool();
  rules.duplicate_artefacts = reader.read_bool();
  rules.hull_growth = reader.read_u8();
  rules.arcade_equipment_change = reader.read_bool();
  rules.old_speed_calculation = reader.read_bool();
  rules.old_missile_bonuses = reader.read_bool();
  for (int index = 0; index < 5; ++index) {
    reader.require_byte(0, "reserved custom rule");
  }
  return rules;
}

GalaxyState read_galaxy_state(GalaxyReader& reader) {
  check_galaxy_version(reader.version());
  GalaxyState state;
  state.selected_mods = reader.read_wide_string_z();
  state.generation_seed = reader.read_u32();
  state.random_state = reader.read_u32();
  state.average_ranger_capital = reader.read_i32();
  state.max_ranger_wealth = reader.read_i32();
  state.average_ranger_strength = reader.read_f32();
  state.best_ranger_strength = reader.read_f32();
  state.tamper_detected = reader.read_bool();
  state.flag0a = reader.read_bool();
  reader.require_i32(0, "reserved galaxy field");
  state.cheat_points = reader.read_i32();
  state.save_count = reader.read_i32();
  state.load_count = reader.read_i32();

  state.custom_weapon_type_count =
      reader.read_count("custom weapon types");
  state.constellation_count = reader.read_count("constellations");
  state.star_count = reader.read_count("stars");
  state.hole_count = reader.read_count("holes");
  state.stored_item_count = reader.read_count("stored items");
  state.jump_gate_count = reader.read_count("jump gates");
  state.planet_count = reader.read_count("planets");
  state.ranger_count = reader.read_count("rangers");
  for (std::int32_t& quota : state.ranger_spawn_quotas) {
    quota = reader.read_i32();
  }
  state.keller_target_star_id = reader.read_u32();
  state.keller_mission_state = reader.read_i32();
  state.temporary_shop_slot_count =
      reader.read_count("temporary shop slots");

  reader.require_byte(0, "galaxy section terminator");
  reader.require_i32(0, "reserved galaxy section");
  state.pirate_count = reader.read_count("pirates");
  state.pirate_clan_count = reader.read_count("pirate clans");
  state.transport_count = reader.read_count("transports");
  state.current_turn = static_cast<std::int32_t>(reader.read_u32());
  for (std::uint8_t& level : state.difficulty_levels) {
    level = reader.read_u8();
  }
  state.player_ranger_id = reader.read_u32();
  state.pending_player_follow_target_id = reader.read_u32();
  state.blazer_ship_id = reader.read_u32();
  state.keller_ship_id = reader.read_u32();
  state.terron_ship_id = reader.read_u32();
  state.player_star_id = reader.read_u32();
  state.piece_creator_target_star_id = reader.read_u32();
  for (std::uint32_t& id : state.eminent_career_ship_ids) {
    id = reader.read_u32();
  }
  state.reserved_message_counter = reader.read_u32();
  state.turns_since_last_ship_message = reader.read_u32();
  state.checksum_scalar_d0 = reader.read_f32();
  for (DominatorResearch& research : state.dominator_research) {
    research.progress = reader.read_f32();
    research.material = reader.read_u32();
  }
  state.checksum_scalar_ec = reader.read_f32();
  state.war_delta_win[1] = reader.read_i32();
  state.war_delta_win[2] = reader.read_i32();
  state.war_delta_win[0] = reader.read_i32();

  state.integrity_value10 = reader.read_i32();
  state.integrity_status = reader.read_i32();
  state.integrity_error = reader.read_i32();
  state.integrity_checksum = reader.read_i32();
  state.ships_in_transit_count = reader.read_count("ships in transit");
  state.terron_weapon_lock_turn = reader.read_i32();
  state.terron_grow_lock_turn = reader.read_i32();
  state.terron_landing_lock_turn = reader.read_i32();
  state.terron_to_star_turn = reader.read_i32();
  state.keller_leave_turn = reader.read_i32();
  state.keller_research_target_star_id = reader.read_u32();
  state.blazer_landing_planet_id = reader.read_u32();
  state.blazer_self_destruct_turn = reader.read_i32();
  state.terron_series_resolved_turn = reader.read_i32();
  state.keller_series_resolved_turn = reader.read_i32();
  state.blazer_series_resolved_turn = reader.read_i32();
  state.pirate_win_turn = reader.read_i32();
  state.pirate_win_type = reader.read_i32();
  state.coalition_defeated_turn = reader.read_i32();
  state.graph_dominator_surfaces_enabled = reader.read_bool();
  state.space_effect_kind = reader.read_u8();
  state.iron_will = reader.read_bool();
  state.dominator_mod_level = reader.read_u8();
  state.technic_mod_enabled = reader.read_u8();
  state.ammo_mod_enabled = reader.read_u8();
  state.god_mod_enabled = reader.read_u8();
  state.ultra_scan_mod_enabled = reader.read_u8();
  state.stasis_mod_enabled = reader.read_u8();
  state.next_planet_news_id = reader.read_u32();
  state.next_special_station_service_turn = reader.read_i32();

  state.next_ship_id = reader.read_u32();
  state.next_item_id = reader.read_u32();
  state.generation_machine_hash = reader.read_u32();
  state.editable_state_applied = reader.read_bool();
  state.finalization_name_encoded = reader.read_wide_string_z();
  state.custom_rules = read_rules(reader);

  if (reader.remaining() != 0) {
    throw GalaxyFormatError("trailing bytes after galaxy state: " +
                            std::to_string(reader.remaining()));
  }
  return state;
}

} // namespace

void write_galaxy(const GalaxyState& state,
                  srhd::resources::ByteBuffer& out,
                  std::uint32_t version) {
  check_galaxy_version(version);
  write_galaxy_state(state, out);
}

srhd::resources::ByteBuffer write_galaxy(const GalaxyState& state,
                                         std::uint32_t version) {
  srhd::resources::ByteBuffer out;
  write_galaxy(state, out, version);
  return out;
}

GalaxyState read_galaxy(const std::uint8_t* data, std::size_t size,
                        std::uint32_t version) {
  check_galaxy_version(version);
  try {
    GalaxyReader reader(data, size, version);
    return read_galaxy_state(reader);
  } catch (const GalaxyFormatError&) {
    throw;
  } catch (const std::exception& error) {
    throw GalaxyFormatError(error.what());
  }
}

GalaxyState read_galaxy(const srhd::resources::ByteBuffer& buffer,
                        std::uint32_t version) {
  return read_galaxy(buffer.data(), buffer.size(), version);
}

int next_galaxy_roll(GalaxyState& state, int bound_a, int bound_b) {
  const std::uint32_t old_seed = state.random_state;
  std::uint32_t seed = old_seed * 7981u + 567u + old_seed / 7981u;
  if (seed == old_seed) {
    seed = seed * 7281u + 517u + seed / 7181u;
  }
  state.random_state = seed;

  const std::int64_t low = std::min(bound_a, bound_b);
  const std::int64_t high = std::max(bound_a, bound_b);
  const std::uint64_t span =
      static_cast<std::uint64_t>(high - low + 1);
  return static_cast<int>(static_cast<std::int64_t>(seed % span) + low);
}

} // namespace srhd::game::galaxy
