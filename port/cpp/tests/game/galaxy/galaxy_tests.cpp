#include "srhd/game/galaxy/galaxy_serialization.hpp"
#include "srhd/game/galaxy/galaxy_state.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using namespace srhd::game::galaxy;

int failures = 0;

void check(bool condition, const std::string& description) {
  if (!condition) {
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", description.c_str());
  }
}

void expect_throw(const std::function<void()>& action,
                  const std::string& description) {
  try {
    action();
  } catch (const std::exception&) {
    return;
  }
  ++failures;
  std::fprintf(stderr, "FAIL: %s (no exception)\n", description.c_str());
}

GalaxyState make_state() {
  GalaxyState state;
  state.selected_mods = u"modA,modB";
  state.generation_seed = 0xDEADBEEFu;
  state.random_state = 123456789u;
  state.average_ranger_capital = -1000;
  state.max_ranger_wealth = 50000;
  state.average_ranger_strength = 12.5f;
  state.best_ranger_strength = 98.25f;
  state.tamper_detected = true;
  state.flag0a = true;
  state.cheat_points = -7;
  state.save_count = 11;
  state.load_count = 12;
  state.custom_weapon_type_count = 3;
  state.constellation_count = 20;
  state.star_count = 80;
  state.hole_count = 4;
  state.stored_item_count = 5;
  state.jump_gate_count = 6;
  state.planet_count = 60;
  state.ranger_count = 30;
  state.ranger_spawn_quotas = {-3, 1, 4, 1, 5};
  state.keller_target_star_id = 77;
  state.keller_mission_state = -2;
  state.temporary_shop_slot_count = 2;
  state.pirate_count = 7;
  state.pirate_clan_count = 8;
  state.transport_count = 9;
  state.current_turn = 730;
  state.difficulty_levels = {1, 2, 3, 4, 5, 6, 7, 0};
  state.player_ranger_id = 101;
  state.pending_player_follow_target_id = 102;
  state.blazer_ship_id = 103;
  state.keller_ship_id = 104;
  state.terron_ship_id = 105;
  state.player_star_id = 106;
  state.piece_creator_target_star_id = 107;
  state.eminent_career_ship_ids = {108, 109, 110};
  state.reserved_message_counter = 111;
  state.turns_since_last_ship_message = 112;
  state.checksum_scalar_d0 = 1.25f;
  state.dominator_research = std::array<DominatorResearch, 3>{
      {DominatorResearch{0.5f, 10}, DominatorResearch{0.75f, 20},
       DominatorResearch{1.0f, 30}}};
  state.checksum_scalar_ec = 2.5f;
  state.war_delta_win = {11, 22, 33};
  state.integrity_value10 = 1;
  state.integrity_status = 2;
  state.integrity_error = 3;
  state.integrity_checksum = 4;
  state.ships_in_transit_count = 5;
  state.terron_weapon_lock_turn = -11;
  state.terron_grow_lock_turn = -12;
  state.terron_landing_lock_turn = -13;
  state.terron_to_star_turn = -14;
  state.keller_leave_turn = -15;
  state.keller_research_target_star_id = 115;
  state.blazer_landing_planet_id = 116;
  state.blazer_self_destruct_turn = -16;
  state.terron_series_resolved_turn = -17;
  state.keller_series_resolved_turn = -18;
  state.blazer_series_resolved_turn = -19;
  state.pirate_win_turn = -20;
  state.pirate_win_type = 3;
  state.coalition_defeated_turn = -21;
  state.graph_dominator_surfaces_enabled = true;
  state.space_effect_kind = 9;
  state.iron_will = true;
  state.dominator_mod_level = 1;
  state.technic_mod_enabled = 2;
  state.ammo_mod_enabled = 3;
  state.god_mod_enabled = 4;
  state.ultra_scan_mod_enabled = 5;
  state.stasis_mod_enabled = 6;
  state.next_planet_news_id = 120;
  state.next_special_station_service_turn = -22;
  state.next_ship_id = 121;
  state.next_item_id = 122;
  state.generation_machine_hash = 0xCAFEBABEu;
  state.editable_state_applied = true;
  state.finalization_name_encoded = u"final";

  GalaxyCustomRules& rules = state.custom_rules;
  rules.enabled = true;
  rules.dominator_strength = 1;
  rules.dominator_aggression = 2;
  rules.dominator_spawn = 3;
  rules.pirate_aggression = 4;
  rules.coalition_aggression = 5;
  rules.asteroid_modifier = 6;
  rules.sun_damage_modifier = 7;
  rules.extra_inventions = 8;
  rules.acryn_modifier = 9;
  rules.node_drop_modifier = 10;
  rules.arcade_drop_value_modifier = 11;
  rules.drop_value_modifier = 12;
  rules.agricultural_planet_weight = 13;
  rules.mixed_planet_weight = 14;
  rules.industrial_planet_weight = 15;
  rules.extra_rangers = 16;
  rules.arcade_hitpoints_modifier = 17;
  rules.arcade_damage_modifier = 18;
  rules.ai_junk_tolerance = 19;
  rules.chaotic_random = true;
  rules.unrestricted_equipment_knowledge = true;
  rules.stations_near_stars = true;
  rules.full_station_targeting = true;
  rules.special_ships = true;
  rules.zero_starting_experience = true;
  rules.arcade_battle_royale = true;
  rules.dominator_racial_weapons = true;
  rules.start_in_center = true;
  rules.max_range_missiles = true;
  rules.old_hyperspace = true;
  rules.pirate_nodes = true;
  rules.ai_use_shops = true;
  rules.stations_use_shop = true;
  rules.duplicate_artefacts = true;
  rules.hull_growth = 20;
  rules.arcade_equipment_change = true;
  rules.old_speed_calculation = true;
  rules.old_missile_bonuses = true;
  return state;
}

GalaxyState make_offset_state() {
  GalaxyState state = make_state();
  state.selected_mods = u"AB";
  state.finalization_name_encoded.clear();
  return state;
}

void check_round_trip(const GalaxyState& expected, const GalaxyState& actual) {
  check(expected.selected_mods == actual.selected_mods, "selected_mods");
  check(expected.generation_seed == actual.generation_seed, "generation_seed");
  check(expected.random_state == actual.random_state, "random_state");
  check(expected.average_ranger_capital == actual.average_ranger_capital,
        "average_ranger_capital");
  check(expected.max_ranger_wealth == actual.max_ranger_wealth,
        "max_ranger_wealth");
  check(expected.average_ranger_strength == actual.average_ranger_strength,
        "average_ranger_strength");
  check(expected.best_ranger_strength == actual.best_ranger_strength,
        "best_ranger_strength");
  check(expected.tamper_detected == actual.tamper_detected, "tamper_detected");
  check(expected.flag0a == actual.flag0a, "flag0a");
  check(expected.cheat_points == actual.cheat_points, "cheat_points");
  check(expected.save_count == actual.save_count, "save_count");
  check(expected.load_count == actual.load_count, "load_count");
  check(expected.custom_weapon_type_count == actual.custom_weapon_type_count,
        "custom_weapon_type_count");
  check(expected.constellation_count == actual.constellation_count,
        "constellation_count");
  check(expected.star_count == actual.star_count, "star_count");
  check(expected.hole_count == actual.hole_count, "hole_count");
  check(expected.stored_item_count == actual.stored_item_count,
        "stored_item_count");
  check(expected.jump_gate_count == actual.jump_gate_count, "jump_gate_count");
  check(expected.planet_count == actual.planet_count, "planet_count");
  check(expected.ranger_count == actual.ranger_count, "ranger_count");
  check(expected.ranger_spawn_quotas == actual.ranger_spawn_quotas,
        "ranger_spawn_quotas");
  check(expected.keller_target_star_id == actual.keller_target_star_id,
        "keller_target_star_id");
  check(expected.keller_mission_state == actual.keller_mission_state,
        "keller_mission_state");
  check(expected.temporary_shop_slot_count == actual.temporary_shop_slot_count,
        "temporary_shop_slot_count");
  check(expected.pirate_count == actual.pirate_count, "pirate_count");
  check(expected.pirate_clan_count == actual.pirate_clan_count,
        "pirate_clan_count");
  check(expected.transport_count == actual.transport_count, "transport_count");
  check(expected.current_turn == actual.current_turn, "current_turn");
  check(expected.difficulty_levels == actual.difficulty_levels,
        "difficulty_levels");
  check(expected.player_ranger_id == actual.player_ranger_id,
        "player_ranger_id");
  check(expected.pending_player_follow_target_id ==
            actual.pending_player_follow_target_id,
        "pending_player_follow_target_id");
  check(expected.blazer_ship_id == actual.blazer_ship_id, "blazer_ship_id");
  check(expected.keller_ship_id == actual.keller_ship_id, "keller_ship_id");
  check(expected.terron_ship_id == actual.terron_ship_id, "terron_ship_id");
  check(expected.player_star_id == actual.player_star_id, "player_star_id");
  check(expected.piece_creator_target_star_id ==
            actual.piece_creator_target_star_id,
        "piece_creator_target_star_id");
  check(expected.eminent_career_ship_ids == actual.eminent_career_ship_ids,
        "eminent_career_ship_ids");
  check(expected.reserved_message_counter == actual.reserved_message_counter,
        "reserved_message_counter");
  check(expected.turns_since_last_ship_message ==
            actual.turns_since_last_ship_message,
        "turns_since_last_ship_message");
  check(expected.checksum_scalar_d0 == actual.checksum_scalar_d0,
        "checksum_scalar_d0");
  for (std::size_t index = 0; index < expected.dominator_research.size();
       ++index) {
    check(expected.dominator_research[index].progress ==
              actual.dominator_research[index].progress,
          "dominator research progress " + std::to_string(index));
    check(expected.dominator_research[index].material ==
              actual.dominator_research[index].material,
          "dominator research material " + std::to_string(index));
  }
  check(expected.checksum_scalar_ec == actual.checksum_scalar_ec,
        "checksum_scalar_ec");
  check(expected.war_delta_win == actual.war_delta_win, "war_delta_win");
  check(expected.integrity_value10 == actual.integrity_value10,
        "integrity_value10");
  check(expected.integrity_status == actual.integrity_status,
        "integrity_status");
  check(expected.integrity_error == actual.integrity_error, "integrity_error");
  check(expected.integrity_checksum == actual.integrity_checksum,
        "integrity_checksum");
  check(expected.ships_in_transit_count == actual.ships_in_transit_count,
        "ships_in_transit_count");
  check(expected.terron_weapon_lock_turn == actual.terron_weapon_lock_turn,
        "terron_weapon_lock_turn");
  check(expected.terron_grow_lock_turn == actual.terron_grow_lock_turn,
        "terron_grow_lock_turn");
  check(expected.terron_landing_lock_turn == actual.terron_landing_lock_turn,
        "terron_landing_lock_turn");
  check(expected.terron_to_star_turn == actual.terron_to_star_turn,
        "terron_to_star_turn");
  check(expected.keller_leave_turn == actual.keller_leave_turn,
        "keller_leave_turn");
  check(expected.keller_research_target_star_id ==
            actual.keller_research_target_star_id,
        "keller_research_target_star_id");
  check(expected.blazer_landing_planet_id == actual.blazer_landing_planet_id,
        "blazer_landing_planet_id");
  check(expected.blazer_self_destruct_turn ==
            actual.blazer_self_destruct_turn,
        "blazer_self_destruct_turn");
  check(expected.terron_series_resolved_turn ==
            actual.terron_series_resolved_turn,
        "terron_series_resolved_turn");
  check(expected.keller_series_resolved_turn ==
            actual.keller_series_resolved_turn,
        "keller_series_resolved_turn");
  check(expected.blazer_series_resolved_turn ==
            actual.blazer_series_resolved_turn,
        "blazer_series_resolved_turn");
  check(expected.pirate_win_turn == actual.pirate_win_turn, "pirate_win_turn");
  check(expected.pirate_win_type == actual.pirate_win_type, "pirate_win_type");
  check(expected.coalition_defeated_turn == actual.coalition_defeated_turn,
        "coalition_defeated_turn");
  check(expected.graph_dominator_surfaces_enabled ==
            actual.graph_dominator_surfaces_enabled,
        "graph_dominator_surfaces_enabled");
  check(expected.space_effect_kind == actual.space_effect_kind,
        "space_effect_kind");
  check(expected.iron_will == actual.iron_will, "iron_will");
  check(expected.dominator_mod_level == actual.dominator_mod_level,
        "dominator_mod_level");
  check(expected.technic_mod_enabled == actual.technic_mod_enabled,
        "technic_mod_enabled");
  check(expected.ammo_mod_enabled == actual.ammo_mod_enabled,
        "ammo_mod_enabled");
  check(expected.god_mod_enabled == actual.god_mod_enabled, "god_mod_enabled");
  check(expected.ultra_scan_mod_enabled == actual.ultra_scan_mod_enabled,
        "ultra_scan_mod_enabled");
  check(expected.stasis_mod_enabled == actual.stasis_mod_enabled,
        "stasis_mod_enabled");
  check(expected.next_planet_news_id == actual.next_planet_news_id,
        "next_planet_news_id");
  check(expected.next_special_station_service_turn ==
            actual.next_special_station_service_turn,
        "next_special_station_service_turn");
  check(expected.next_ship_id == actual.next_ship_id, "next_ship_id");
  check(expected.next_item_id == actual.next_item_id, "next_item_id");
  check(expected.generation_machine_hash == actual.generation_machine_hash,
        "generation_machine_hash");
  check(expected.editable_state_applied == actual.editable_state_applied,
        "editable_state_applied");
  check(expected.finalization_name_encoded == actual.finalization_name_encoded,
        "finalization_name_encoded");

  const GalaxyCustomRules& left = expected.custom_rules;
  const GalaxyCustomRules& right = actual.custom_rules;
  check(left.enabled == right.enabled, "rules.enabled");
  check(left.dominator_strength == right.dominator_strength,
        "rules.dominator_strength");
  check(left.dominator_aggression == right.dominator_aggression,
        "rules.dominator_aggression");
  check(left.dominator_spawn == right.dominator_spawn, "rules.dominator_spawn");
  check(left.pirate_aggression == right.pirate_aggression,
        "rules.pirate_aggression");
  check(left.coalition_aggression == right.coalition_aggression,
        "rules.coalition_aggression");
  check(left.asteroid_modifier == right.asteroid_modifier,
        "rules.asteroid_modifier");
  check(left.sun_damage_modifier == right.sun_damage_modifier,
        "rules.sun_damage_modifier");
  check(left.extra_inventions == right.extra_inventions,
        "rules.extra_inventions");
  check(left.acryn_modifier == right.acryn_modifier, "rules.acryn_modifier");
  check(left.node_drop_modifier == right.node_drop_modifier,
        "rules.node_drop_modifier");
  check(left.arcade_drop_value_modifier == right.arcade_drop_value_modifier,
        "rules.arcade_drop_value_modifier");
  check(left.drop_value_modifier == right.drop_value_modifier,
        "rules.drop_value_modifier");
  check(left.agricultural_planet_weight == right.agricultural_planet_weight,
        "rules.agricultural_planet_weight");
  check(left.mixed_planet_weight == right.mixed_planet_weight,
        "rules.mixed_planet_weight");
  check(left.industrial_planet_weight == right.industrial_planet_weight,
        "rules.industrial_planet_weight");
  check(left.extra_rangers == right.extra_rangers, "rules.extra_rangers");
  check(left.arcade_hitpoints_modifier == right.arcade_hitpoints_modifier,
        "rules.arcade_hitpoints_modifier");
  check(left.arcade_damage_modifier == right.arcade_damage_modifier,
        "rules.arcade_damage_modifier");
  check(left.ai_junk_tolerance == right.ai_junk_tolerance,
        "rules.ai_junk_tolerance");
  check(left.chaotic_random == right.chaotic_random, "rules.chaotic_random");
  check(left.unrestricted_equipment_knowledge ==
            right.unrestricted_equipment_knowledge,
        "rules.unrestricted_equipment_knowledge");
  check(left.stations_near_stars == right.stations_near_stars,
        "rules.stations_near_stars");
  check(left.full_station_targeting == right.full_station_targeting,
        "rules.full_station_targeting");
  check(left.special_ships == right.special_ships, "rules.special_ships");
  check(left.zero_starting_experience == right.zero_starting_experience,
        "rules.zero_starting_experience");
  check(left.arcade_battle_royale == right.arcade_battle_royale,
        "rules.arcade_battle_royale");
  check(left.dominator_racial_weapons == right.dominator_racial_weapons,
        "rules.dominator_racial_weapons");
  check(left.start_in_center == right.start_in_center, "rules.start_in_center");
  check(left.max_range_missiles == right.max_range_missiles,
        "rules.max_range_missiles");
  check(left.old_hyperspace == right.old_hyperspace, "rules.old_hyperspace");
  check(left.pirate_nodes == right.pirate_nodes, "rules.pirate_nodes");
  check(left.ai_use_shops == right.ai_use_shops, "rules.ai_use_shops");
  check(left.stations_use_shop == right.stations_use_shop,
        "rules.stations_use_shop");
  check(left.duplicate_artefacts == right.duplicate_artefacts,
        "rules.duplicate_artefacts");
  check(left.hull_growth == right.hull_growth, "rules.hull_growth");
  check(left.arcade_equipment_change == right.arcade_equipment_change,
        "rules.arcade_equipment_change");
  check(left.old_speed_calculation == right.old_speed_calculation,
        "rules.old_speed_calculation");
  check(left.old_missile_bonuses == right.old_missile_bonuses,
        "rules.old_missile_bonuses");
}

void test_round_trip() {
  const GalaxyState state = make_state();
  const auto buffer = write_galaxy(state);
  check_round_trip(state, read_galaxy(buffer, kCurrentSaveVersion));
  check_round_trip(state,
                   read_galaxy(buffer.data(), buffer.size(),
                               kCurrentSaveVersion));

  srhd::resources::ByteBuffer combined;
  combined.add_u32(0x11223344u);
  write_galaxy(state, combined);
  check(combined.size() == buffer.size() + 4, "write appends to buffer");
  check(combined.get_u32_at(0) == 0x11223344u, "write preserves prefix");
}

void test_exact_field_order() {
  const GalaxyState state = make_offset_state();
  const auto buffer = write_galaxy(state);
  const auto& bytes = buffer.bytes();

  check(bytes.size() == 359, "projection size");
  const std::array<std::uint8_t, 6> prefix{'A', 0, 'B', 0, 0, 0};
  check(std::equal(prefix.begin(), prefix.end(), bytes.begin()),
        "selected_mods is first");
  check(bytes[6] == 0xEF && bytes[7] == 0xBE && bytes[8] == 0xAD &&
            bytes[9] == 0xDE,
        "generation_seed follows selected_mods");
  check(bytes[10] == 0x15 && bytes[11] == 0xCD && bytes[12] == 0x5B &&
            bytes[13] == 0x07,
        "random_state follows generation_seed");
  check(bytes[30] == 1 && bytes[31] == 1, "boolean fields are one byte");
  check(bytes[32] == 0 && bytes[33] == 0 && bytes[34] == 0 &&
            bytes[35] == 0,
        "reserved integer is zero");
  check(bytes[48] == 3 && bytes[49] == 0, "custom weapon count is u16");
  check(bytes[52] == 80 && bytes[53] == 0, "star count is u16");
  check(bytes[94] == 0, "section terminator byte");
  check(bytes[95] == 0 && bytes[96] == 0 && bytes[97] == 0 &&
            bytes[98] == 0,
        "section terminator integer");
  check(bytes[105] == 0xDA && bytes[106] == 0x02 && bytes[107] == 0 &&
            bytes[108] == 0,
        "current_turn is u32");
  check(bytes[197] == 22 && bytes[201] == 33 && bytes[205] == 11,
        "war_delta_win order is 1, 2, 0");
  check(bytes[315] == 1, "custom rules start at enabled");
  check(bytes[316] == 1 && bytes[334] == 19, "custom rules byte run");
  check(bytes[335] == 1 && bytes[349] == 1, "custom rules boolean run");
  check(bytes[350] == 20, "hull_growth follows boolean run");
  check(bytes[354] == 0 && bytes[358] == 0, "trailing rule flags are zero");
}

void test_damaged_inputs() {
  const GalaxyState state = make_offset_state();
  const auto valid = write_galaxy(state);
  const auto& bytes = valid.bytes();

  for (std::size_t size = 0; size < bytes.size(); ++size) {
    expect_throw(
        [&] { read_galaxy(bytes.data(), size, kCurrentSaveVersion); },
        "truncated input at " + std::to_string(size));
  }

  expect_throw([&] { read_galaxy(bytes.data(), bytes.size(), 43); },
               "version below minimum");
  expect_throw([&] { read_galaxy(bytes.data(), bytes.size(), 168); },
               "version above current");
  expect_throw([&] { read_galaxy(bytes.data(), bytes.size(), 166); },
               "unsupported historical projection version");
  expect_throw([&] { write_galaxy(state, 44); },
               "write rejects historical version");
  expect_throw([&] { read_galaxy(nullptr, 4, kCurrentSaveVersion); },
               "null buffer with nonzero size");

  auto overflow = bytes;
  overflow[52] = 0xFF;
  overflow[53] = 0xFF;
  expect_throw(
      [&] { read_galaxy(overflow.data(), overflow.size(), kCurrentSaveVersion); },
      "star count overflow");

  auto terminator = bytes;
  terminator[94] = 1;
  expect_throw(
      [&] {
        read_galaxy(terminator.data(), terminator.size(), kCurrentSaveVersion);
      },
      "bad section terminator");

  auto boolean = bytes;
  boolean[30] = 2;
  expect_throw(
      [&] {
        read_galaxy(boolean.data(), boolean.size(), kCurrentSaveVersion);
      },
      "non-canonical boolean");

  auto reserved = bytes;
  reserved[32] = 1;
  expect_throw(
      [&] {
        read_galaxy(reserved.data(), reserved.size(), kCurrentSaveVersion);
      },
      "nonzero reserved field");

  auto rule_flag = bytes;
  rule_flag[354] = 1;
  expect_throw(
      [&] {
        read_galaxy(rule_flag.data(), rule_flag.size(), kCurrentSaveVersion);
      },
      "nonzero trailing rule flag");

  auto trailing = bytes;
  trailing.push_back(0);
  expect_throw(
      [&] {
        read_galaxy(trailing.data(), trailing.size(), kCurrentSaveVersion);
      },
      "trailing bytes");

  const std::vector<std::uint8_t> unterminated(8194, 0x41);
  expect_throw(
      [&] {
        read_galaxy(unterminated.data(), unterminated.size(),
                    kCurrentSaveVersion);
      },
      "unterminated wide string");

  GalaxyState invalid = make_state();
  invalid.star_count = static_cast<std::uint16_t>(kMaxEntityCount + 1);
  expect_throw([&] { write_galaxy(invalid); }, "write rejects count overflow");

  invalid = make_state();
  invalid.selected_mods.assign(kMaxWideStringUnits + 1, u'x');
  expect_throw([&] { write_galaxy(invalid); }, "write rejects long string");

  invalid = make_state();
  invalid.selected_mods = std::u16string{u'a', u'\0', u'b'};
  expect_throw([&] { write_galaxy(invalid); }, "write rejects embedded NUL");
}

std::uint32_t expected_next_seed(std::uint32_t seed) {
  const std::uint32_t stepped = seed * 7981u + 567u + seed / 7981u;
  if (stepped == seed) {
    return stepped * 7281u + 517u + stepped / 7181u;
  }
  return stepped;
}

void test_rng_determinism() {
  GalaxyState first;
  GalaxyState second;
  first.random_state = 1;
  second.random_state = 1;

  const int first_roll = next_galaxy_roll(first, 0, 360);
  check(first_roll == 245, "first roll matches NextRandomIntRange(0,360,1)");
  check(first.random_state == expected_next_seed(1),
        "seed advances as NextRandomIntRange");
  check(next_galaxy_roll(second, 0, 360) == first_roll,
        "same seed produces the same first roll");

  GalaxyState large_seed;
  large_seed.random_state = 100000u;
  const int large_roll = next_galaxy_roll(large_seed, 0, 360);
  check(large_seed.random_state == expected_next_seed(100000u),
        "seed advance includes the div term");
  check(large_roll != first_roll, "different seed gives different roll");

  GalaxyState forward;
  GalaxyState reversed;
  forward.random_state = 777u;
  reversed.random_state = 777u;
  check(next_galaxy_roll(forward, 9, 5) ==
            next_galaxy_roll(reversed, 5, 9),
        "reversed bounds are normalized");
  check(forward.random_state == reversed.random_state,
        "bounds order does not change the seed");

  std::vector<int> sequence_a;
  std::vector<int> sequence_b;
  for (int index = 0; index < 64; ++index) {
    sequence_a.push_back(next_galaxy_roll(first, 0, 360));
    sequence_b.push_back(next_galaxy_roll(second, 0, 360));
  }
  check(sequence_a == sequence_b, "roll sequences are deterministic");
  check(first.random_state == second.random_state,
        "seeds advance identically");

  const GalaxyState original = make_state();
  const auto buffer = write_galaxy(original);
  GalaxyState state = original;
  GalaxyState restored = read_galaxy(buffer, kCurrentSaveVersion);
  check(next_galaxy_roll(state, 1, 1000) ==
            next_galaxy_roll(restored, 1, 1000),
        "round trip preserves RNG stream");
}

} // namespace

int main() {
  test_round_trip();
  test_exact_field_order();
  test_damaged_inputs();
  test_rng_determinism();
  if (failures != 0) {
    std::fprintf(stderr, "%d galaxy test(s) failed\n", failures);
    return 1;
  }
  return 0;
}
