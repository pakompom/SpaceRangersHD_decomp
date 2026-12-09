#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace srhd::game::galaxy {

inline constexpr std::uint32_t kCurrentSaveVersion = 167;
inline constexpr std::uint32_t kMinimumLoadableSaveVersion = 44;
inline constexpr std::size_t kMaxEntityCount = 10000;
inline constexpr std::size_t kMaxWideStringUnits = 4096;

struct DominatorResearch {
  float progress = 0.0f;
  std::uint32_t material = 0;
};

struct GalaxyCustomRules {
  bool enabled = false;
  std::uint8_t dominator_strength = 0;
  std::uint8_t dominator_aggression = 0;
  std::uint8_t dominator_spawn = 0;
  std::uint8_t pirate_aggression = 0;
  std::uint8_t coalition_aggression = 0;
  std::uint8_t asteroid_modifier = 0;
  std::uint8_t sun_damage_modifier = 0;
  std::uint8_t extra_inventions = 0;
  std::uint8_t acryn_modifier = 0;
  std::uint8_t node_drop_modifier = 0;
  std::uint8_t arcade_drop_value_modifier = 0;
  std::uint8_t drop_value_modifier = 0;
  std::uint8_t agricultural_planet_weight = 0;
  std::uint8_t mixed_planet_weight = 0;
  std::uint8_t industrial_planet_weight = 0;
  std::uint8_t extra_rangers = 0;
  std::uint8_t arcade_hitpoints_modifier = 0;
  std::uint8_t arcade_damage_modifier = 0;
  std::uint8_t ai_junk_tolerance = 0;
  bool chaotic_random = false;
  bool unrestricted_equipment_knowledge = false;
  bool stations_near_stars = false;
  bool full_station_targeting = false;
  bool special_ships = false;
  bool zero_starting_experience = false;
  bool arcade_battle_royale = false;
  bool dominator_racial_weapons = false;
  bool start_in_center = false;
  bool max_range_missiles = false;
  bool old_hyperspace = false;
  bool pirate_nodes = false;
  bool ai_use_shops = false;
  bool stations_use_shop = false;
  bool duplicate_artefacts = false;
  std::uint8_t hull_growth = 0;
  bool arcade_equipment_change = false;
  bool old_speed_calculation = false;
  bool old_missile_bonuses = false;
};

struct GalaxyState {
  std::u16string selected_mods;
  std::uint32_t generation_seed = 0;
  std::uint32_t random_state = 0;
  std::int32_t average_ranger_capital = 0;
  std::int32_t max_ranger_wealth = 0;
  float average_ranger_strength = 0.0f;
  float best_ranger_strength = 0.0f;
  bool tamper_detected = false;
  bool flag0a = false;
  std::int32_t cheat_points = 0;
  std::int32_t save_count = 0;
  std::int32_t load_count = 0;
  std::uint16_t custom_weapon_type_count = 0;
  std::uint16_t constellation_count = 0;
  std::uint16_t star_count = 0;
  std::uint16_t hole_count = 0;
  std::uint16_t stored_item_count = 0;
  std::uint16_t jump_gate_count = 0;
  std::uint16_t planet_count = 0;
  std::uint16_t ranger_count = 0;
  std::array<std::int32_t, 5> ranger_spawn_quotas{};
  std::uint32_t keller_target_star_id = 0;
  std::int32_t keller_mission_state = 0;
  std::uint16_t temporary_shop_slot_count = 0;
  std::uint16_t pirate_count = 0;
  std::uint16_t pirate_clan_count = 0;
  std::uint16_t transport_count = 0;
  std::int32_t current_turn = 0;
  std::array<std::uint8_t, 8> difficulty_levels{};
  std::uint32_t player_ranger_id = 0;
  std::uint32_t pending_player_follow_target_id = 0;
  std::uint32_t blazer_ship_id = 0;
  std::uint32_t keller_ship_id = 0;
  std::uint32_t terron_ship_id = 0;
  std::uint32_t player_star_id = 0;
  std::uint32_t piece_creator_target_star_id = 0;
  std::array<std::uint32_t, 3> eminent_career_ship_ids{};
  std::uint32_t reserved_message_counter = 0;
  std::uint32_t turns_since_last_ship_message = 0;
  float checksum_scalar_d0 = 0.0f;
  std::array<DominatorResearch, 3> dominator_research{};
  float checksum_scalar_ec = 0.0f;
  std::array<std::int32_t, 3> war_delta_win{};
  std::int32_t integrity_value10 = 0;
  std::int32_t integrity_status = 0;
  std::int32_t integrity_error = 0;
  std::int32_t integrity_checksum = 0;
  std::uint16_t ships_in_transit_count = 0;
  std::int32_t terron_weapon_lock_turn = 0;
  std::int32_t terron_grow_lock_turn = 0;
  std::int32_t terron_landing_lock_turn = 0;
  std::int32_t terron_to_star_turn = 0;
  std::int32_t keller_leave_turn = 0;
  std::uint32_t keller_research_target_star_id = 0;
  std::uint32_t blazer_landing_planet_id = 0;
  std::int32_t blazer_self_destruct_turn = 0;
  std::int32_t terron_series_resolved_turn = 0;
  std::int32_t keller_series_resolved_turn = 0;
  std::int32_t blazer_series_resolved_turn = 0;
  std::int32_t pirate_win_turn = 0;
  std::int32_t pirate_win_type = 0;
  std::int32_t coalition_defeated_turn = 0;
  bool graph_dominator_surfaces_enabled = false;
  std::uint8_t space_effect_kind = 0;
  bool iron_will = false;
  std::uint8_t dominator_mod_level = 0;
  std::uint8_t technic_mod_enabled = 0;
  std::uint8_t ammo_mod_enabled = 0;
  std::uint8_t god_mod_enabled = 0;
  std::uint8_t ultra_scan_mod_enabled = 0;
  std::uint8_t stasis_mod_enabled = 0;
  std::uint32_t next_planet_news_id = 0;
  std::int32_t next_special_station_service_turn = 0;
  std::uint32_t next_ship_id = 0;
  std::uint32_t next_item_id = 0;
  std::uint32_t generation_machine_hash = 0;
  bool editable_state_applied = false;
  std::u16string finalization_name_encoded;
  GalaxyCustomRules custom_rules{};
};

} // namespace srhd::game::galaxy
